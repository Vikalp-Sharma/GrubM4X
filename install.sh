#!/usr/bin/env bash
set -euo pipefail

SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EFI_DST="/boot/efi/EFI/GrubM4X"
FEDORA_SHIM="/boot/efi/EFI/fedora/shim.efi"
SHIM_BACKUP="${EFI_DST}/shim.efi.orig"
GRUB_DEFAULT_FILE="/etc/default/grub"
ORIG_BACKUP="${EFI_DST}/grub.default.orig"

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

if [ ! -d /sys/firmware/efi ]; then
  echo "[!] UEFI firmware is required for GrubM4X." >&2
  exit 1
fi

if command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1 && [ -f "${SRC_DIR}/src/grubm4x.c" ]; then
  echo "[*] Building grubm4x.efi..."
  x86_64-w64-mingw32-gcc -O2 -Wall -Wextra -ffreestanding -fno-stack-protector -mno-stack-arg-probe \
    -nostdlib -Wl,--subsystem,10 -e efi_main \
    -I"${SRC_DIR}/src" "${SRC_DIR}/src/grubm4x.c" -o "${SRC_DIR}/grubm4x.efi"
fi

if [ ! -f "${SRC_DIR}/grubm4x.efi" ]; then
  echo "[!] Missing ${SRC_DIR}/grubm4x.efi" >&2
  exit 1
fi

echo "[*] Installing GrubM4X UEFI selector to ${EFI_DST}..."
install -d -m 0700 "${EFI_DST}"
install -m 0644 "${SRC_DIR}/grubm4x.efi" "${EFI_DST}/grubm4x.efi"
install -m 0644 "${SRC_DIR}/Car-1.png" "${EFI_DST}/Car-1.png"
install -m 0644 "${SRC_DIR}/Car-2.png" "${EFI_DST}/Car-2.png"
install -m 0644 "${SRC_DIR}/grubm4x.cfg" "${EFI_DST}/grubm4x.cfg"

# Pre-generate lossless .gm4x fast-load frame cache for instant UEFI startup (~30ms)
python3 - "${EFI_DST}" <<'PY'
import os, struct, sys
from PIL import Image

dst_dir = sys.argv[1]
for name in ("Car-1", "Car-2"):
    png_path = os.path.join(dst_dir, f"{name}.png")
    raw_path = os.path.join(dst_dir, f"{name}.gm4x")
    png_sz = os.path.getsize(png_path)
    im = Image.open(png_path).convert("RGB")
    w, h = im.size
    rgb = im.tobytes()
    # Convert RGB -> BGR24 for 1:1 GOP loading without zlib decode delay on boot
    bgr = bytearray(len(rgb))
    bgr[0::3] = rgb[2::3]
    bgr[1::3] = rgb[1::3]
    bgr[2::3] = rgb[0::3]
    with open(raw_path, "wb") as f:
        f.write(struct.pack("<4sIII", b"GM4X", w, h, png_sz))
        f.write(bgr)
    os.chmod(raw_path, 0o644)
    print(f"[*] Cached {raw_path} ({w}x{h}, {os.path.getsize(raw_path)} bytes)")
PY

# Preserve original /etc/default/grub once
if [ ! -f "${ORIG_BACKUP}" ]; then
  if [ -f /boot/grub2/themes/GrubM4X/grub.default.orig ]; then
    cp -a /boot/grub2/themes/GrubM4X/grub.default.orig "${ORIG_BACKUP}"
  elif [ -f "${GRUB_DEFAULT_FILE}" ]; then
    cp -a "${GRUB_DEFAULT_FILE}" "${ORIG_BACKUP}"
  fi
fi

# Remove legacy GrubM4X GRUB theme hooks (menu box & terminal-box transitions)
rm -f /etc/grub.d/30_s_grubm4x /etc/grub.d/30_z_grubm4x /etc/grub.d/31_grubm4x
rm -rf /boot/grub2/themes/GrubM4X

if [ -f /etc/grub.d/30_os-prober ] && grep -q "GrubM4X transition" /etc/grub.d/30_os-prober; then
  python3 - <<'PY'
import re
p = "/etc/grub.d/30_os-prober"
txt = open(p, "r", encoding="utf-8").read()
txt = re.sub(r"\t# GrubM4X transition.*?\tfi\n", "", txt, flags=re.S)
open(p, "w", encoding="utf-8").write(txt)
PY
fi

if [ -f /etc/grub.d/30_uefi-firmware ] && grep -q -- "--class efi" /etc/grub.d/30_uefi-firmware; then
  python3 - <<'PY'
p = "/etc/grub.d/30_uefi-firmware"
txt = open(p, "r", encoding="utf-8").read()
txt = txt.replace(" --class efi \\$menuentry_id_option 'uefi-firmware'", " \\$menuentry_id_option 'uefi-firmware'")
open(p, "w", encoding="utf-8").write(txt)
PY
fi

# Configure Fedora GRUB for instant silent kernel handoff (no second menu, no black box)
echo "[*] Configuring Fedora GRUB for silent handoff..."
python3 - "${GRUB_DEFAULT_FILE}" <<'PY'
import sys

p = sys.argv[1]
txt = open(p, "r", encoding="utf-8").read()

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

open(p, "w", encoding="utf-8").write("\n".join(out) + "\n")
PY

echo "[*] Regenerating /boot/grub2/grub.cfg..."
grub2-mkconfig -o /boot/grub2/grub.cfg
grub2-script-check /boot/grub2/grub.cfg

# Remove any separate GrubM4X NVRAM entry (Insyde/HP firmware reorders custom NVRAM entries behind OS Boot Manager)
while IFS= read -r boot_id; do
  [ -n "${boot_id}" ] && efibootmgr -b "${boot_id}" -B >/dev/null
done < <(efibootmgr | awk '/GrubM4X/{ if (match($1, /Boot([0-9A-Fa-f]{4})/, m)) print m[1] }')

# Install at Boot0000's \EFI\fedora\shim.efi so UEFI always boots GrubM4X first (with original shim backed up cleanly)
if [ -f "${FEDORA_SHIM}" ]; then
  if ! grep -qa "GRUBM4X_MAGIC_V1" "${FEDORA_SHIM}" 2>/dev/null; then
    echo "[*] Backing up original ${FEDORA_SHIM} -> ${SHIM_BACKUP}..."
    cp -a "${FEDORA_SHIM}" "${SHIM_BACKUP}"
  fi
  install -m 0700 "${SRC_DIR}/grubm4x.efi" "${FEDORA_SHIM}"
else
  # Fallback for distros without shim.efi: create NVRAM entry directly
  ESP_SRC="$(findmnt -n -o SOURCE /boot/efi)"
  DISK_NAME="$(lsblk -no PKNAME "${ESP_SRC}" | head -n 1)"
  PART_NUM="$(lsblk -no PARTN "${ESP_SRC}" | head -n 1)"
  efibootmgr -c -d "/dev/${DISK_NAME}" -p "${PART_NUM}" -L "GrubM4X" -l '\EFI\GrubM4X\grubm4x.efi'
fi

echo "[+] GrubM4X installed cleanly!"
echo "    Left Arrow  (Car-1.png) -> Windows"
echo "    Right Arrow (Car-2.png) -> Fedora (Default)"
echo "    Enter                   -> Boot selected OS"
