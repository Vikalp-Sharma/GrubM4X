#!/usr/bin/env bash
set -euo pipefail

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

rm -f /etc/grub.d/30_s_grubm4x /etc/grub.d/30_z_grubm4x /etc/grub.d/31_grubm4x

if [ -f /etc/grub.d/30_os-prober ] && grep -q "GrubM4X transition" /etc/grub.d/30_os-prober; then
  python3 - <<'PY'
import re
p = "/etc/grub.d/30_os-prober"
txt = open(p, "r", encoding="utf-8").read()
txt = re.sub(
    r"\t# GrubM4X transition.*?\tfi\n",
    "",
    txt,
    flags=re.S,
)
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

if [ -f /boot/grub2/themes/GrubM4X/grub.default.orig ]; then
  mv /boot/grub2/themes/GrubM4X/grub.default.orig /etc/default/grub
fi

rm -rf /boot/grub2/themes/GrubM4X

grub2-mkconfig -o /boot/grub2/grub.cfg
grub2-script-check /boot/grub2/grub.cfg
echo "[+] Restored previous GRUB configuration cleanly."
