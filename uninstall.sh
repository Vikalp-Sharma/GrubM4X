#!/usr/bin/env bash
set -euo pipefail

EFI_DST="/boot/efi/EFI/GrubM4X"
FEDORA_SHIM="/boot/efi/EFI/fedora/shim.efi"

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

systemctl disable --now grubm4x-sync.path grubm4x-sync.service 2>/dev/null || true
rm -f /etc/systemd/system/grubm4x-sync.path \
      /etc/systemd/system/grubm4x-sync.service \
      /etc/kernel/install.d/99z-grubm4x-sync.install \
      /usr/local/sbin/grubm4x-sync
systemctl daemon-reload 2>/dev/null || true

while IFS= read -r boot_id; do
  [ -n "${boot_id}" ] && efibootmgr -b "${boot_id}" -B >/dev/null
done < <(efibootmgr | awk '/GrubM4X/{ if (match($1, /Boot([0-9A-Fa-f]{4})/, m)) print m[1] }')

if [ -f "${EFI_DST}/shim.efi.orig" ]; then
  mv -f "${EFI_DST}/shim.efi.orig" "${FEDORA_SHIM}"
fi

if [ -f "${EFI_DST}/grub.default.orig" ]; then
  mv -f "${EFI_DST}/grub.default.orig" /etc/default/grub
fi

rm -rf "${EFI_DST}"
rm -f /etc/grub.d/30_s_grubm4x /etc/grub.d/30_z_grubm4x /etc/grub.d/31_grubm4x

if [ -f /etc/grub.d/30_os-prober ] && grep -q "GrubM4X transition" /etc/grub.d/30_os-prober; then
  python3 - <<'PY'
import re
p = "/etc/grub.d/30_os-prober"
txt = open(p, "r", encoding="utf-8").read()
txt = re.sub(r"\t# GrubM4X transition.*?\tfi\n", "", txt, flags=re.S)
open(p, "w", encoding="utf-8").write(txt)
PY
fi

grub2-mkconfig -o /boot/grub2/grub.cfg
grub2-script-check /boot/grub2/grub.cfg
echo "[+] GrubM4X uninstalled and GRUB/EFI restored cleanly."
