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
install -d -m 0755 /usr/local/sbin /etc/kernel/install.d "${SYSTEMD_DIR}"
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

systemctl daemon-reload
systemctl enable grubm4x-sync.path grubm4x-sync.service >/dev/null
systemctl restart grubm4x-sync.path >/dev/null

echo "[+] GrubM4X installed cleanly with automatic kernel & shim sync!"
echo "    Left Arrow  (Car-1.png) -> Windows"
echo "    Right Arrow (Car-2.png) -> Fedora (Default)"
echo "    Enter                   -> Boot selected OS"
