#!/usr/bin/env bash
set -euo pipefail

EFI_DST="/boot/efi/EFI/GrubM4X"
FEDORA_SHIM="/boot/efi/EFI/fedora/shim.efi"

if [ "${EUID}" -ne 0 ]; then
  exec sudo -E bash "$0" "$@"
fi

if [ -x /usr/local/bin/m4x-perf ]; then
  /usr/local/bin/m4x-perf disable >/dev/null 2>&1 || true
fi
if [ -x /usr/local/bin/m4x-oled ]; then
  /usr/local/bin/m4x-oled off >/dev/null 2>&1 || true
fi

TARGET_USER="${SUDO_USER:-$(logname 2>/dev/null || true)}"
TARGET_HOME=""
if [ -n "${TARGET_USER}" ] && [ "${TARGET_USER}" != "root" ]; then
  TARGET_UID="$(id -u "${TARGET_USER}" 2>/dev/null || true)"
  TARGET_HOME="$(getent passwd "${TARGET_USER}" | cut -d: -f6 || true)"
  BUS_ADDR="${DBUS_SESSION_BUS_ADDRESS:-}"
  if [ -z "${BUS_ADDR}" ] && [ -n "${TARGET_UID}" ] && [ -S "/run/user/${TARGET_UID}/bus" ]; then
    BUS_ADDR="unix:path=/run/user/${TARGET_UID}/bus"
  fi
  if [ -n "${BUS_ADDR}" ] && [ -n "${TARGET_UID}" ]; then
    sudo -u "${TARGET_USER}" \
      HOME="${TARGET_HOME}" \
      XDG_RUNTIME_DIR="/run/user/${TARGET_UID}" \
      DBUS_SESSION_BUS_ADDRESS="${BUS_ADDR}" \
      gnome-extensions disable m4x-power-mode@vikalp >/dev/null 2>&1 || true
    sudo -u "${TARGET_USER}" \
      HOME="${TARGET_HOME}" \
      XDG_RUNTIME_DIR="/run/user/${TARGET_UID}" \
      DBUS_SESSION_BUS_ADDRESS="${BUS_ADDR}" \
      systemctl --user disable --now m4x-oled.service >/dev/null 2>&1 || true
  fi
fi

systemctl --global disable m4x-oled.service 2>/dev/null || true
systemctl disable --now grubm4x-sync.path grubm4x-sync.service m4x-perf.timer m4x-perf.service 2>/dev/null || true
rm -f /etc/systemd/system/grubm4x-sync.path \
      /etc/systemd/system/grubm4x-sync.service \
      /etc/systemd/system/m4x-perf.timer \
      /etc/systemd/system/m4x-perf.service \
      /etc/systemd/user/m4x-oled.service \
      /etc/kernel/install.d/99z-grubm4x-sync.install \
      /usr/local/sbin/grubm4x-sync \
      /usr/local/bin/m4x-perf \
      /usr/local/bin/m4x-oled \
      /etc/udev/rules.d/99-m4x-perf.rules \
      /usr/lib/systemd/system-sleep/m4x-perf \
      /etc/tuned/m4x-mode.enabled \
      /etc/tuned/m4x-oled.preset
rm -rf /etc/tuned/profiles/M4X \
       /usr/share/color/icc/GrubM4X \
       /usr/share/gnome-shell/extensions/m4x-power-mode@vikalp
if [ -n "${TARGET_HOME}" ]; then
  rm -f "${TARGET_HOME}"/.local/share/icc/GrubM4X-*.icc "${TARGET_HOME}/.config/m4x-oled.preset"
fi
if [ -f /etc/tuned/ppd.conf.orig ]; then
  mv -f /etc/tuned/ppd.conf.orig /etc/tuned/ppd.conf
fi
udevadm control --reload-rules 2>/dev/null || true
systemctl daemon-reload 2>/dev/null || true
systemctl try-restart tuned-ppd.service 2>/dev/null || true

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
echo "[+] GrubM4X uninstalled and GRUB/EFI/TuneD restored cleanly."
