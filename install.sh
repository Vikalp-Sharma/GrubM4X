#!/usr/bin/env bash
set -euo pipefail

SRC_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
EFI_DST="/boot/efi/EFI/GrubM4X"
FEDORA_SHIM="/boot/efi/EFI/fedora/shim.efi"
GRUB_DEFAULT_FILE="/etc/default/grub"
ORIG_BACKUP="${EFI_DST}/grub.default.orig"
SYNC_BIN="/usr/local/sbin/grubm4x-sync"
KERNEL_HOOK="/etc/kernel/install.d/99z-grubm4x-sync.install"
SYSTEMD_DIR="/etc/systemd/system"
M4X_PERF_BIN="/usr/local/bin/m4x-perf"
M4X_TUNED_DIR="/etc/tuned/profiles/M4X"
M4X_OLED_BIN="/usr/local/bin/m4x-oled"
M4X_OLED_UNIT="/etc/systemd/user/m4x-oled.service"
M4X_EXT_UUID="m4x-power-mode@vikalp"
M4X_EXT_DIR="/usr/share/gnome-shell/extensions/${M4X_EXT_UUID}"

TARGET_USER="${SUDO_USER:-$(logname 2>/dev/null || true)}"
TARGET_UID=""
TARGET_HOME=""
BUS_ADDR=""
if [ -n "${TARGET_USER}" ] && [ "${TARGET_USER}" != "root" ]; then
  TARGET_UID="$(id -u "${TARGET_USER}" 2>/dev/null || true)"
  TARGET_HOME="$(getent passwd "${TARGET_USER}" | cut -d: -f6 || true)"
  BUS_ADDR="${DBUS_SESSION_BUS_ADDRESS:-}"
  if [ -z "${BUS_ADDR}" ] && [ -n "${TARGET_UID}" ] && [ -S "/run/user/${TARGET_UID}/bus" ]; then
    BUS_ADDR="unix:path=/run/user/${TARGET_UID}/bus"
  fi
fi

run_target_user() {
  [ -n "${TARGET_USER}" ] && [ -n "${TARGET_UID}" ] && [ -n "${BUS_ADDR}" ] || return 1
  sudo -u "${TARGET_USER}" \
    HOME="${TARGET_HOME}" \
    XDG_RUNTIME_DIR="/run/user/${TARGET_UID}" \
    DBUS_SESSION_BUS_ADDRESS="${BUS_ADDR}" \
    "$@"
}

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

if [ ! -d /sys/firmware/efi ]; then
  echo "[!] UEFI firmware is required for GrubM4X." >&2
  exit 1
fi

if command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1 && [ -f "${SRC_DIR}/src/grubm4x.c" ] && \
   { [ ! -f "${SRC_DIR}/grubm4x.efi" ] || [ "${SRC_DIR}/src/grubm4x.c" -nt "${SRC_DIR}/grubm4x.efi" ] || [ "${SRC_DIR}/src/png_decode.h" -nt "${SRC_DIR}/grubm4x.efi" ]; }; then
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

# Preserve original /etc/default/grub once
if [ ! -f "${ORIG_BACKUP}" ] && [ -f "${GRUB_DEFAULT_FILE}" ]; then
  if [ -f /boot/grub2/themes/GrubM4X/grub.default.orig ]; then
    cp -f /boot/grub2/themes/GrubM4X/grub.default.orig "${ORIG_BACKUP}"
  else
    cp -f "${GRUB_DEFAULT_FILE}" "${ORIG_BACKUP}"
  fi
fi

# Install runtime sync helper and automatic kernel/systemd hooks
install -d -m 0755 /usr/local/sbin /usr/local/bin /etc/kernel/install.d "${SYSTEMD_DIR}" /etc/udev/rules.d /usr/lib/systemd/system-sleep
install -m 0755 "${SRC_DIR}/sync.sh" "${SYNC_BIN}"
install -m 0755 "${SRC_DIR}/hooks/99z-grubm4x-sync.install" "${KERNEL_HOOK}"
install -m 0644 "${SRC_DIR}/hooks/grubm4x-sync.service" "${SYSTEMD_DIR}/grubm4x-sync.service"
install -m 0644 "${SRC_DIR}/hooks/grubm4x-sync.path" "${SYSTEMD_DIR}/grubm4x-sync.path"

echo "[*] Syncing kernels, GRUB silent config, frame cache, and shim.efi..."
"${SYNC_BIN}" --force

if [ ! -f "${FEDORA_SHIM}" ]; then
  # Fallback for distros without shim.efi: create NVRAM entry directly
  ESP_SRC="$(findmnt -n -o SOURCE /boot/efi)"
  DISK_NAME="$(lsblk -no PKNAME "${ESP_SRC}" | head -n 1)"
  PART_NUM="$(lsblk -no PARTN "${ESP_SRC}" | head -n 1)"
  efibootmgr -c -d "/dev/${DISK_NAME}" -p "${PART_NUM}" -L "GrubM4X" -l '\EFI\GrubM4X\grubm4x.efi'
fi

# Install M4X maximum performance mode bundle
if [ -d "${SRC_DIR}/m4x-performance" ]; then
  echo "[*] Installing M4X Maximum Performance Mode..."
  rm -rf /etc/tuned/profiles/max-performance
  install -d -m 0755 "${M4X_TUNED_DIR}"
  install -m 0755 "${SRC_DIR}/m4x-performance/m4x-perf.sh" "${M4X_PERF_BIN}"
  install -m 0644 "${SRC_DIR}/m4x-performance/tuned.conf" "${M4X_TUNED_DIR}/tuned.conf"
  install -m 0755 "${SRC_DIR}/m4x-performance/script.sh" "${M4X_TUNED_DIR}/script.sh"
  install -m 0644 "${SRC_DIR}/m4x-performance/m4x-perf.service" "${SYSTEMD_DIR}/m4x-perf.service"
  install -m 0644 "${SRC_DIR}/m4x-performance/m4x-perf.timer" "${SYSTEMD_DIR}/m4x-perf.timer"
  install -m 0644 "${SRC_DIR}/m4x-performance/99-m4x-perf.rules" /etc/udev/rules.d/99-m4x-perf.rules
  install -m 0755 "${SRC_DIR}/m4x-performance/m4x-perf-sleep" /usr/lib/systemd/system-sleep/m4x-perf

  # Keep GNOME's stock Performance profile mapped to throughput-performance
  # so M4X appears as a dedicated top tier via m4x-power-mode@vikalp.
  if [ -f /etc/tuned/ppd.conf.orig ]; then
    mv -f /etc/tuned/ppd.conf.orig /etc/tuned/ppd.conf
  fi

  if [ -d "${SRC_DIR}/m4x-performance/gnome-extension" ]; then
    install -d -m 0755 "${M4X_EXT_DIR}"
    install -m 0644 "${SRC_DIR}/m4x-performance/gnome-extension/metadata.json" "${M4X_EXT_DIR}/metadata.json"
    install -m 0644 "${SRC_DIR}/m4x-performance/gnome-extension/extension.js" "${M4X_EXT_DIR}/extension.js"
    install -m 0644 "${SRC_DIR}/m4x-performance/gnome-extension/stylesheet.css" "${M4X_EXT_DIR}/stylesheet.css"

    run_target_user gnome-extensions enable "${M4X_EXT_UUID}" >/dev/null 2>&1 || true
    run_target_user python3 - "${M4X_EXT_UUID}" <<'PY' >/dev/null 2>&1 || true
import ast, subprocess, sys
uuid = sys.argv[1]
for key, add in [("enabled-extensions", True), ("disabled-extensions", False)]:
    raw = subprocess.check_output(["gsettings", "get", "org.gnome.shell", key], text=True).strip()
    if raw.startswith("@as "):
        raw = "[]"
    items = list(ast.literal_eval(raw))
    if add and uuid not in items:
        items.append(uuid)
        subprocess.check_call(["gsettings", "set", "org.gnome.shell", key, repr(items)])
    elif not add and uuid in items:
        items = [x for x in items if x != uuid]
        subprocess.check_call(["gsettings", "set", "org.gnome.shell", key, repr(items)])
PY
  fi

  udevadm control --reload-rules >/dev/null 2>&1 || true
fi

# Install GrubM4X OLED-like IPS display calibration bundle
if [ -d "${SRC_DIR}/m4x-oled" ]; then
  echo "[*] Installing GrubM4X OLED Display Calibration..."
  install -d -m 0755 /etc/systemd/user /usr/share/color/icc/GrubM4X
  install -m 0755 "${SRC_DIR}/m4x-oled/m4x-oled.py" "${M4X_OLED_BIN}"
  install -m 0644 "${SRC_DIR}/m4x-oled/m4x-oled.service" "${M4X_OLED_UNIT}"
  systemctl --global enable m4x-oled.service >/dev/null 2>&1 || true
  if [ -n "${TARGET_HOME}" ]; then
    rm -f "${TARGET_HOME}/.local/share/icc/BOE-eDP1-eDP-OLED.icc" \
          "${TARGET_HOME}/.local/share/icc/build_oled_tune.py"
  fi
  run_target_user systemctl --user daemon-reload >/dev/null 2>&1 || true
  "${M4X_OLED_BIN}" ensure >/dev/null 2>&1 || true
fi

systemctl daemon-reload
systemctl enable grubm4x-sync.path grubm4x-sync.service >/dev/null
systemctl restart grubm4x-sync.path >/dev/null

if [ -x "${M4X_PERF_BIN}" ]; then
  systemctl try-restart tuned-ppd.service >/dev/null 2>&1 || true
  "${M4X_PERF_BIN}" enable
fi

echo "[+] GrubM4X installed cleanly with automatic kernel/shim sync and M4X performance mode!"
echo "    Left Arrow  (Car-1.png) -> Windows"
echo "    Right Arrow (Car-2.png) -> Fedora (Default)"
echo "    Enter                   -> Boot selected OS"
