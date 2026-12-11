#!/usr/bin/env bash
set -euo pipefail

EFI_DST="/boot/efi/EFI/GrubM4X"
GRUBM4X_EFI="${EFI_DST}/grubm4x.efi"
FEDORA_SHIM="/boot/efi/EFI/fedora/shim.efi"
SHIM_BACKUP="${EFI_DST}/shim.efi.orig"
GRUB_DEFAULT_FILE="/etc/default/grub"
GRUB_CFG="/boot/grub2/grub.cfg"
STATE_FILE="${EFI_DST}/.synced_state"
LOCK_FILE="/run/lock/grubm4x-sync.lock"

FORCE=0
QUIET=0
for arg in "$@"; do
  case "$arg" in
    --force) FORCE=1 ;;
    --quiet) QUIET=1 ;;
  esac
done

log() {
  if [ "${QUIET}" -eq 0 ]; then
    echo "$@"
  fi
}

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

if [ ! -d /sys/firmware/efi ] || [ ! -f "${GRUBM4X_EFI}" ]; then
  exit 0
fi

mkdir -p /run/lock
exec 9>"${LOCK_FILE}"
flock -w 30 9

CHANGES=0

# 1. Clean legacy GrubM4X GRUB theme hooks if present
if [ -f /etc/grub.d/30_s_grubm4x ] || [ -f /etc/grub.d/30_z_grubm4x ] || [ -f /etc/grub.d/31_grubm4x ] || [ -d /boot/grub2/themes/GrubM4X ]; then
  rm -f /etc/grub.d/30_s_grubm4x /etc/grub.d/30_z_grubm4x /etc/grub.d/31_grubm4x
  rm -rf /boot/grub2/themes/GrubM4X
  CHANGES=1
fi

if [ -f /etc/grub.d/30_os-prober ] && grep -q "GrubM4X transition" /etc/grub.d/30_os-prober; then
  python3 - <<'PY'
import re
p = "/etc/grub.d/30_os-prober"
txt = open(p, "r", encoding="utf-8").read()
txt = re.sub(r"\t# GrubM4X transition.*?\tfi\n", "", txt, flags=re.S)
open(p, "w", encoding="utf-8").write(txt)
PY
  CHANGES=1
fi

if [ -f /etc/grub.d/30_uefi-firmware ] && grep -q -- "--class efi" /etc/grub.d/30_uefi-firmware; then
  python3 - <<'PY'
p = "/etc/grub.d/30_uefi-firmware"
txt = open(p, "r", encoding="utf-8").read()
txt = txt.replace(" --class efi \\$menuentry_id_option 'uefi-firmware'", " \\$menuentry_id_option 'uefi-firmware'")
open(p, "w", encoding="utf-8").write(txt)
PY
  CHANGES=1
fi

# 2. Enforce silent zero-flash GRUB handoff in /etc/default/grub only when drifted
GRUB_CHANGED=$(python3 - "${GRUB_DEFAULT_FILE}" <<'PY'
import os, sys

p = sys.argv[1]
txt = open(p, "r", encoding="utf-8").read() if os.path.isfile(p) else ""

settings = {
    "GRUB_TIMEOUT": "0",
    "GRUB_TIMEOUT_STYLE": '"hidden"',
    "GRUB_TERMINAL_OUTPUT": '"console"',
    "GRUB_DISABLE_SUBMENU": "true",
    "GRUB_GFXPAYLOAD_LINUX": '"keep"',
}
drop_keys = {"GRUB_THEME", "GRUB_BACKGROUND", "GRUB_GFXMODE", "export GRUB_COLOR_NORMAL", "export GRUB_COLOR_HIGHLIGHT"}

out = []
seen = set()
for line in txt.splitlines():
    key = line.split("=", 1)[0].strip()
    if key in drop_keys:
        continue
    if key in settings:
        out.append(f"{key}={settings[key]}")
        seen.add(key)
    else:
        out.append(line)

for k, v in settings.items():
    if k not in seen:
        out.append(f"{k}={v}")

new_txt = "\n".join(out) + "\n"
if new_txt != txt:
    open(p, "w", encoding="utf-8").write(new_txt)
    print("1")
else:
    print("0")
PY
)
if [ "${GRUB_CHANGED}" = "1" ]; then
  log "[*] Updated /etc/default/grub for silent GrubM4X handoff."
  CHANGES=1
fi

# 3. Sync pre-decoded .gm4x frame cache whenever PNGs change or --force is passed
python3 - "${EFI_DST}" "${FORCE}" <<'PY'
import os, struct, sys
from PIL import Image

dst_dir = sys.argv[1]
force = sys.argv[2] == "1"

for name in ("Car-1", "Car-2"):
    png_path = os.path.join(dst_dir, f"{name}.png")
    raw_path = os.path.join(dst_dir, f"{name}.gm4x")
    if not os.path.isfile(png_path):
        continue
    png_sz = os.path.getsize(png_path)
    needs_regen = force or not os.path.isfile(raw_path)
    if not needs_regen:
        try:
            with open(raw_path, "rb") as f:
                hdr = f.read(16)
            magic, w, h, rec_sz = struct.unpack("<4sIII", hdr)
            if magic != b"GM4X" or rec_sz != png_sz or os.path.getmtime(png_path) > os.path.getmtime(raw_path):
                needs_regen = True
        except Exception:
            needs_regen = True
    if not needs_regen:
        continue
    im = Image.open(png_path).convert("RGB")
    w, h = im.size
    rgb = im.tobytes()
    bgr = bytearray(len(rgb))
    bgr[0::3] = rgb[2::3]
    bgr[1::3] = rgb[1::3]
    bgr[2::3] = rgb[0::3]
    with open(raw_path, "wb") as f:
        f.write(struct.pack("<4sIII", b"GM4X", w, h, png_sz))
        f.write(bgr)
    os.chmod(raw_path, 0o644)
    print(f"[*] Refreshed {raw_path} ({w}x{h})")
PY

# 4. Sync newest installed Fedora kernel -> BLS entries, grubby default, saved_entry & grub.cfg
LATEST_VER=""
while IFS= read -r v; do
  [ -n "$v" ] || continue
  if [ -f "/boot/vmlinuz-${v}" ] && compgen -G "/boot/loader/entries/*${v}*.conf" >/dev/null; then
    LATEST_VER="$v"
  fi
done < <(ls -1 /boot/vmlinuz-* 2>/dev/null | sed 's|.*/vmlinuz-||' | grep -v 'rescue' | sort -V)

if [ -n "${LATEST_VER}" ]; then
  TARGET_VMLINUZ="/boot/vmlinuz-${LATEST_VER}"
  python3 - "${LATEST_VER}" <<'PY'
import glob, os, re, sys

latest = sys.argv[1]
for path in sorted(glob.glob("/boot/loader/entries/*.conf")):
    txt = open(path, "r", encoding="utf-8").read()
    if "rescue" in os.path.basename(path):
        continue
    want_title = "Fedora Linux" if latest in os.path.basename(path) else "Fedora Linux (Fallback)"
    new_txt, n = re.subn(r"(?m)^title .*$", f"title {want_title}", txt, count=1)
    if n > 0 and new_txt != txt:
        open(path, "w", encoding="utf-8").write(new_txt)
        print(f"BLS_UPDATED:{path} -> {want_title}")
PY

  CUR_DEFAULT="$(grubby --default-kernel 2>/dev/null || true)"
  if [ "${CUR_DEFAULT}" != "${TARGET_VMLINUZ}" ]; then
    grubby --set-default="${TARGET_VMLINUZ}" >/dev/null
    log "[*] Synced default kernel to ${LATEST_VER}."
    CHANGES=1
  fi

  ENTRY_FILE=$(ls -1 /boot/loader/entries/*"${LATEST_VER}"*.conf 2>/dev/null | head -n 1 || true)
  if [ -n "${ENTRY_FILE}" ]; then
    ENTRY_ID="$(basename "${ENTRY_FILE}" .conf)"
    CUR_SAVED="$(grub2-editenv /boot/grub2/grubenv list 2>/dev/null | awk -F= '$1=="saved_entry"{print $2}')"
    if [ "${CUR_SAVED}" != "${ENTRY_ID}" ]; then
      grub2-editenv /boot/grub2/grubenv set "saved_entry=${ENTRY_ID}"
      log "[*] Synced grubenv saved_entry=${ENTRY_ID}."
      CHANGES=1
    fi
  fi
fi

# Build state signature across BLS entries, default kernel, and /etc/default/grub
CUR_STATE="$( {
  echo "latest=${LATEST_VER}"
  ls -1 /boot/loader/entries/*.conf 2>/dev/null || true
  sha256sum "${GRUB_DEFAULT_FILE}" 2>/dev/null || true
  sha256sum /boot/loader/entries/*.conf 2>/dev/null || true
} | sha256sum | awk '{print $1}' )"
PREV_STATE="$(cat "${STATE_FILE}" 2>/dev/null || true)"

if [ "${FORCE}" -eq 1 ] || [ ! -f "${GRUB_CFG}" ] || [ "${CUR_STATE}" != "${PREV_STATE}" ] || [ "${CHANGES}" -eq 1 ]; then
  log "[*] Regenerating ${GRUB_CFG} for kernel ${LATEST_VER:-current}..."
  grub2-mkconfig -o "${GRUB_CFG}" >/dev/null 2>&1
  grub2-script-check "${GRUB_CFG}"
  printf '%s\n' "${CUR_STATE}" > "${STATE_FILE}"
  chmod 0644 "${STATE_FILE}" 2>/dev/null || true
  log "[+] GRUB config synced to ${LATEST_VER:-current}."
fi

# 5. Keep HP Insyde Boot0000 pointed to GrubM4X (auto-recover if shim RPM overwrote shim.efi)
while IFS= read -r boot_id; do
  [ -n "${boot_id}" ] && efibootmgr -b "${boot_id}" -B >/dev/null 2>&1 || true
done < <(efibootmgr 2>/dev/null | awk '/GrubM4X/{ if (match($1, /Boot([0-9A-Fa-f]{4})/, m)) print m[1] }')

if [ -f "${FEDORA_SHIM}" ]; then
  if ! grep -qa "GRUBM4X_MAGIC_V1" "${FEDORA_SHIM}" 2>/dev/null; then
    log "[*] Upstream Fedora shim detected at ${FEDORA_SHIM}; backing up and restoring GrubM4X..."
    cp -f "${FEDORA_SHIM}" "${SHIM_BACKUP}"
    cp -f "${GRUBM4X_EFI}" "${FEDORA_SHIM}"
  elif ! cmp -s "${GRUBM4X_EFI}" "${FEDORA_SHIM}"; then
    log "[*] Updating ${FEDORA_SHIM} with rebuilt GrubM4X EFI binary..."
    cp -f "${GRUBM4X_EFI}" "${FEDORA_SHIM}"
  fi
fi
