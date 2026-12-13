#!/usr/bin/env bash
# M4X power/performance enforcer
#
# Tiers (on battery):
#   > 15% battery  -> full    (green)  : full M4X max performance
#   <= 15% battery -> medium  (yellow) : scaled CPU/GPU, auto fans, lower RAPL
#   <= 10% battery -> low     (red)    : power-save CPU/GPU, turbo off, lowest RAPL
# On AC power the full tier is always used.
#
# AMD GPU control uses the amdgpu/ROCm DPM sysfs interface
# (power_dpm_force_performance_level = high|auto|low).
set -euo pipefail

FLAG_FILE="/etc/tuned/m4x-mode.enabled"
STATE_FILE="/run/m4x-perf.tier"
SYS="${M4X_SYSFS:-/sys}"
RED_MAX=10
YELLOW_MAX=15

write_if_diff() {
  local val="$1" path="$2" cur=""
  [ -w "${path}" ] || return 0
  cur="$(cat "${path}" 2>/dev/null || true)"
  if [ "${cur}" != "${val}" ]; then
    printf '%s\n' "${val}" > "${path}" 2>/dev/null || true
  fi
}

write_state() {
  [ -w "$(dirname "${STATE_FILE}")" ] || return 0
  printf '%s\n' "$1" > "${STATE_FILE}" 2>/dev/null || true
}

battery_capacity() {
  local b
  for b in "${SYS}"/class/power_supply/BAT*; do
    [ -r "${b}/capacity" ] || continue
    cat "${b}/capacity" 2>/dev/null
    return 0
  done
  return 1
}

ac_online() {
  local a
  for a in "${SYS}"/class/power_supply/A*; do
    [ -r "${a}/type" ] || continue
    [ "$(cat "${a}/type" 2>/dev/null || true)" = "Mains" ] || continue
    [ "$(cat "${a}/online" 2>/dev/null || echo 0)" = "1" ] && { echo 1; return 0; }
  done
  echo 0
}

current_tier() {
  local cap
  if [ "$(ac_online)" = "1" ]; then echo "full"; return 0; fi
  if ! cap="$(battery_capacity)"; then echo "full"; return 0; fi
  case "${cap}" in ''|*[!0-9]*) echo "full"; return 0 ;; esac
  if [ "${cap}" -le "${RED_MAX}" ]; then
    echo "red"
  elif [ "${cap}" -le "${YELLOW_MAX}" ]; then
    echo "yellow"
  else
    echo "full"
  fi
}

# Re-assert the TuneD M4X profile if something (PPD, a desktop switch) moved it.
# M4X_IN_TUNED_SWITCH guards against recursion through script.sh -> m4x-perf apply.
ensure_tuned_profile() {
  [ "${M4X_IN_TUNED_SWITCH:-0}" = "1" ] && return 0
  [ -f "${FLAG_FILE}" ] || return 0
  command -v tuned-adm >/dev/null 2>&1 || return 0
  local cur=""
  cur="$(tuned-adm active 2>/dev/null | sed -n 's/^Current active profile: //p' || true)"
  [ "${cur}" = "M4X" ] && return 0
  M4X_IN_TUNED_SWITCH=1 tuned-adm profile M4X >/dev/null 2>&1 || true
}

set_governor() {
  local g
  for g in "${SYS}"/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    write_if_diff "$1" "${g}"
  done
}

set_epp() {
  local f
  for f in "${SYS}"/devices/system/cpu/cpu*/cpufreq/energy_performance_preference; do
    write_if_diff "$1" "${f}"
  done
}

set_epb() {
  local f
  for f in "${SYS}"/devices/system/cpu/cpu*/cpufreq/energy_performance_bias; do
    write_if_diff "$1" "${f}"
  done
}

set_pstate() {
  local p="${SYS}/devices/system/cpu/intel_pstate"
  [ -d "${p}" ] || return 0
  write_if_diff "$1" "${p}/min_perf_pct"
  write_if_diff "$2" "${p}/max_perf_pct"
  write_if_diff "$3" "${p}/no_turbo"
  write_if_diff "$4" "${p}/hwp_dynamic_boost"
}

set_rapl() {
  local r
  for r in "${SYS}/class/powercap/intel-rapl:0" "${SYS}/class/powercap/intel-rapl-mmio:0"; do
    [ -d "${r}" ] || continue
    write_if_diff "$1" "${r}/constraint_0_power_limit_uw"
    write_if_diff "$2" "${r}/constraint_1_power_limit_uw"
  done
}

# ROCm/amdgpu: force level is high|auto|low, state is performance|balanced|battery.
set_amd_gpu() {
  local level="$1" state="$2" card
  for card in "${SYS}"/class/drm/card[0-9]*; do
    [ -d "${card}/device" ] || continue
    write_if_diff "${level}" "${card}/device/power_dpm_force_performance_level"
    write_if_diff "${state}" "${card}/device/power_dpm_state"
  done
}

set_intel_gpu() {
  local card rp0 rpn
  for card in "${SYS}"/class/drm/card[0-9]*; do
    [ -w "${card}/gt_min_freq_mhz" ] || continue
    rp0="$(cat "${card}/gt_RP0_freq_mhz" 2>/dev/null || true)"
    rpn="$(cat "${card}/gt_RPn_freq_mhz" 2>/dev/null || true)"
    case "$1" in
      max)
        [ -n "${rp0}" ] || continue
        write_if_diff "${rp0}" "${card}/gt_max_freq_mhz"
        write_if_diff "${rp0}" "${card}/gt_boost_freq_mhz"
        write_if_diff "${rp0}" "${card}/gt_min_freq_mhz"
        ;;
      scale)
        [ -n "${rp0}" ] && write_if_diff "${rp0}" "${card}/gt_max_freq_mhz"
        [ -n "${rpn}" ] && write_if_diff "${rpn}" "${card}/gt_min_freq_mhz"
        ;;
    esac
  done
}

set_thermal_policy() {
  local tz
  for tz in "${SYS}"/class/thermal/thermal_zone*; do
    [ -e "${tz}/type" ] || continue
    [ "$(cat "${tz}/type" 2>/dev/null || true)" = "acpitz" ] || continue
    [ -w "${tz}/policy" ] || continue
    if grep -qw "$1" "${tz}/available_policies" 2>/dev/null; then
      write_if_diff "$1" "${tz}/policy"
    fi
  done
}

set_fans() {
  local cd ctype max_st
  for cd in "${SYS}"/class/thermal/cooling_device*; do
    [ -e "${cd}/type" ] || continue
    ctype="$(cat "${cd}/type" 2>/dev/null || true)"
    case "${ctype}" in
      Fan)
        if [ "$1" = "max" ]; then
          max_st="$(cat "${cd}/max_state" 2>/dev/null || echo 1)"
          write_if_diff "${max_st}" "${cd}/cur_state"
        else
          write_if_diff "0" "${cd}/cur_state"
        fi
        ;;
      "TCC Offset")
        if [ "$1" = "max" ]; then write_if_diff "0" "${cd}/cur_state"; else write_if_diff "5" "${cd}/cur_state"; fi
        ;;
      intel_powerclamp)
        write_if_diff "0" "${cd}/cur_state"
        ;;
    esac
  done

  local pwm_en hname
  for pwm_en in "${SYS}"/class/hwmon/hwmon*/pwm*_enable; do
    [ -w "${pwm_en}" ] || continue
    hname="$(cat "$(dirname "${pwm_en}")/name" 2>/dev/null || true)"
    case "${hname}" in
      *hp*|*victus*|*omen*|*asus*|*dell*)
        if [ "$1" = "max" ]; then printf '0\n' > "${pwm_en}" 2>/dev/null || true
        else printf '2\n' > "${pwm_en}" 2>/dev/null || true
        fi
        ;;
    esac
  done
}

# Storage / PCIe / USB / audio / Wi-Fi stay at full speed in every M4X tier.
apply_io() {
  local pol q rota ctrl wdev
  for pol in "${SYS}"/class/scsi_host/host*/link_power_management_policy; do
    write_if_diff "max_performance" "${pol}"
  done

  for q in "${SYS}"/block/sd*/queue "${SYS}"/block/nvme*/queue; do
    [ -d "${q}" ] || continue
    rota="$(cat "${q}/rotational" 2>/dev/null || echo 1)"
    if [ -w "${q}/scheduler" ]; then
      if [ "${rota}" = "0" ]; then
        if grep -qw "mq-deadline" "${q}/scheduler" 2>/dev/null && ! grep -qw "\\[mq-deadline\\]" "${q}/scheduler" 2>/dev/null; then
          printf 'mq-deadline\n' > "${q}/scheduler" 2>/dev/null || true
        elif grep -qw "none" "${q}/scheduler" 2>/dev/null && ! grep -qw "\\[none\\]" "${q}/scheduler" 2>/dev/null && ! grep -qw "mq-deadline" "${q}/scheduler" 2>/dev/null; then
          printf 'none\n' > "${q}/scheduler" 2>/dev/null || true
        fi
      else
        if grep -qw "bfq" "${q}/scheduler" 2>/dev/null && ! grep -qw "\\[bfq\\]" "${q}/scheduler" 2>/dev/null; then
          printf 'bfq\n' > "${q}/scheduler" 2>/dev/null || true
        fi
      fi
    fi
    write_if_diff "4096" "${q}/read_ahead_kb"
    write_if_diff "256" "${q}/nr_requests"
  done

  for ctrl in "${SYS}"/bus/pci/devices/*/power/control "${SYS}"/bus/usb/devices/*/power/control; do
    write_if_diff "on" "${ctrl}"
  done

  write_if_diff "performance" "${SYS}/module/pcie_aspm/parameters/policy"
  write_if_diff "0" "${SYS}/module/snd_hda_intel/parameters/power_save"
  write_if_diff "N" "${SYS}/module/snd_hda_intel/parameters/power_save_controller"

  if command -v iw >/dev/null 2>&1; then
    for wdev in $(iw dev 2>/dev/null | awk '$1=="Interface"{print $2}'); do
      iw dev "${wdev}" set power_save off >/dev/null 2>&1 || true
    done
  fi
}

apply_full() {
  set_pstate 100 100 0 1
  set_governor performance
  set_epp performance
  set_epb 0
  if command -v cpupower >/dev/null 2>&1; then
    cpupower set -b 0 >/dev/null 2>&1 || true
  fi

  set_thermal_policy user_space
  set_fans max
  set_rapl 25000000 44000000

  if command -v systemctl >/dev/null 2>&1 && systemctl is-active --quiet intel_lpmd.service 2>/dev/null; then
    systemctl stop intel_lpmd.service >/dev/null 2>&1 || true
  fi

  set_intel_gpu max
  set_amd_gpu high performance
  apply_io
  write_state full
}

apply_medium() {
  set_pstate 30 100 0 1
  set_governor powersave
  set_epp balance_performance
  set_epb 6
  set_thermal_policy step_wise
  set_fans auto
  set_rapl 15000000 30000000
  set_intel_gpu scale
  set_amd_gpu auto balanced
  apply_io
  write_state yellow
}

apply_low() {
  set_pstate 5 60 1 0
  set_governor powersave
  set_epp power
  set_epb 15
  set_thermal_policy step_wise
  set_fans auto
  set_rapl 8000000 15000000
  set_intel_gpu scale
  set_amd_gpu low battery
  apply_io
  write_state red
}

apply_tier() {
  local tier="$1"
  case "${tier}" in
    red) apply_low ;;
    yellow) apply_medium ;;
    *) apply_full ;;
  esac
}

restore_auto() {
  rm -f "${FLAG_FILE}" "${STATE_FILE}"

  set_thermal_policy step_wise
  set_fans auto
  set_rapl 15000000 35000000
  set_intel_gpu scale
  set_amd_gpu auto balanced
}

cmd_apply() {
  local tier
  tier="$(current_tier)"
  [ -n "${M4X_FORCE_TIER:-}" ] && tier="${M4X_FORCE_TIER}"
  case "${tier}" in red|yellow|full) ;; *) tier="full" ;; esac

  mkdir -p /etc/tuned 2>/dev/null || true
  touch "${FLAG_FILE}" 2>/dev/null || true
  ensure_tuned_profile
  apply_tier "${tier}"
}

cmd_check() {
  local tier="${1:-$(current_tier)}" gov epp min max nt ok=0 path cur
  case "${tier}" in
    red)    gov=powersave;   epp=power;               min=5;   max=60;  nt=1 ;;
    yellow) gov=powersave;   epp=balance_performance; min=30;  max=100; nt=0 ;;
    *)      gov=performance; epp=performance;         min=100; max=100; nt=0 ;;
  esac

  check_one() {
    path="$1"; want="$2"
    [ -e "${path}" ] || return 0
    cur="$(cat "${path}" 2>/dev/null || true)"
    if [ "${cur}" != "${want}" ]; then
      echo "M4X check: ${path} = '${cur}', expected '${want}'" >&2
      ok=1
    fi
  }

  check_one "${SYS}/devices/system/cpu/cpu0/cpufreq/scaling_governor" "${gov}"
  check_one "${SYS}/devices/system/cpu/cpu0/cpufreq/energy_performance_preference" "${epp}"
  check_one "${SYS}/devices/system/cpu/intel_pstate/min_perf_pct" "${min}"
  check_one "${SYS}/devices/system/cpu/intel_pstate/max_perf_pct" "${max}"
  check_one "${SYS}/devices/system/cpu/intel_pstate/no_turbo" "${nt}"
  return "${ok}"
}

color_for() {
  case "$1" in
    red) printf '\033[31m' ;;
    yellow) printf '\033[33m' ;;
    *) printf '\033[32m' ;;
  esac
}

show_status() {
  local tier cap ac
  tier="$(current_tier)"
  if ! cap="$(battery_capacity)"; then cap="?"; fi
  ac="$(ac_online)"

  echo "=== M4X Performance Mode Status ==="
  echo "Mode flag  : $( [ -f "${FLAG_FILE}" ] && echo 'ENABLED' || echo 'disabled' )"
  echo "TuneD      : $(tuned-adm active 2>/dev/null | sed 's/Current active profile: //')"
  echo "Battery    : ${cap}%  (AC online: ${ac})"
  if [ -t 1 ]; then
    printf 'Tier       : %s%s\033[0m\n' "$(color_for "${tier}")" \
      "$(case "${tier}" in red) echo 'RED - LOW POWER (<=10%)' ;; yellow) echo 'YELLOW - MEDIUM (11-15%)' ;; *) echo 'GREEN - FULL SPEED (>15%)' ;; esac)"
  else
    echo "Tier       : $(case "${tier}" in red) echo 'RED - LOW POWER (<=10%)' ;; yellow) echo 'YELLOW - MEDIUM (11-15%)' ;; *) echo 'GREEN - FULL SPEED (>15%)' ;; esac)"
  fi
  echo "CPU PState : min=$(cat "${SYS}/devices/system/cpu/intel_pstate/min_perf_pct" 2>/dev/null || echo '?')% max=$(cat "${SYS}/devices/system/cpu/intel_pstate/max_perf_pct" 2>/dev/null || echo '?')% no_turbo=$(cat "${SYS}/devices/system/cpu/intel_pstate/no_turbo" 2>/dev/null || echo '?') gov=$(cat "${SYS}/devices/system/cpu/cpu0/cpufreq/scaling_governor" 2>/dev/null || echo '?') epp=$(cat "${SYS}/devices/system/cpu/cpu0/cpufreq/energy_performance_preference" 2>/dev/null || echo '?')"
  echo "RAPL PL1/2 : $(cat "${SYS}/class/powercap/intel-rapl:0/constraint_0_power_limit_uw" 2>/dev/null || echo '?') uW / $(cat "${SYS}/class/powercap/intel-rapl:0/constraint_1_power_limit_uw" 2>/dev/null || echo '?') uW"
  local fans="" cd t
  for cd in "${SYS}"/class/thermal/cooling_device*; do
    [ -e "${cd}/type" ] || continue
    t="$(cat "${cd}/type" 2>/dev/null || true)"
    if [ "${t}" = "Fan" ] || [ "${t}" = "TCC Offset" ]; then
      fans="${fans} $(basename "${cd}")(${t})=$(cat "${cd}/cur_state" 2>/dev/null)/$(cat "${cd}/max_state" 2>/dev/null)"
    fi
  done
  echo "Thermal    :${fans}"
  local card
  for card in "${SYS}"/class/drm/card[0-9]*; do
    [ -e "${card}/gt_min_freq_mhz" ] && echo "Intel GPU  : min=$(cat "${card}/gt_min_freq_mhz") act=$(cat "${card}/gt_act_freq_mhz" 2>/dev/null) max=$(cat "${card}/gt_max_freq_mhz") MHz"
    [ -e "${card}/device/power_dpm_force_performance_level" ] && echo "AMD GPU    : level=$(cat "${card}/device/power_dpm_force_performance_level") state=$(cat "${card}/device/power_dpm_state" 2>/dev/null)"
  done
  local h
  for h in "${SYS}"/class/hwmon/hwmon*; do
    if [ "$(cat "${h}/name" 2>/dev/null || true)" = "coretemp" ]; then
      echo "CPU Temp   : $(( $(cat "${h}/temp1_input") / 1000 )) C"
    fi
  done
}

usage() {
  cat >&2 <<EOF
Usage: $0 {enable|disable|apply|restore|status|tier|check}
  enable   install/activate M4X mode, TuneD profile, timer and current tier
  disable  stop enforcing M4X and return to system defaults
  apply    re-apply the tier for the current battery state (used by timer/udev)
  restore  remove M4X flag and restore safe defaults
  status   show tier, battery, CPU/GPU/fan/RAPL state
  tier     print the current tier (full|yellow|red)
  check    exit 0 if the live state matches the current tier
Battery tiers: <=${RED_MAX}% red/low, ${RED_MAX}-${YELLOW_MAX}% yellow/medium, >${YELLOW_MAX}% full. AC = full.
Override for testing: M4X_FORCE_TIER=red|yellow|full $0 apply
EOF
}

need_root() {
  [ -n "${M4X_SYSFS:-}" ] && return 0   # fake-sysfs test mode stays unprivileged
  [ "${EUID}" -eq 0 ] || exec sudo -E bash "$0" "$@"
}

case "${1:-status}" in
  apply|max|on)
    need_root "$@"
    cmd_apply
    ;;
  restore|off|auto)
    need_root "$@"
    restore_auto
    ;;
  enable)
    need_root "$@"
    mkdir -p /etc/tuned 2>/dev/null || true
    touch "${FLAG_FILE}" 2>/dev/null || true
    M4X_IN_TUNED_SWITCH=1 tuned-adm profile M4X >/dev/null 2>&1 || true
    systemctl enable --now m4x-perf.service m4x-perf.timer >/dev/null 2>&1 || true
    systemctl restart m4x-perf.timer >/dev/null 2>&1 || true
    cmd_apply
    show_status
    ;;
  disable)
    need_root "$@"
    systemctl disable --now m4x-perf.timer >/dev/null 2>&1 || true
    restore_auto
    tuned-adm profile balanced >/dev/null 2>&1 || true
    show_status
    ;;
  status)
    show_status
    ;;
  tier)
    current_tier
    ;;
  check)
    cmd_check "${2:-}"
    ;;
  *)
    usage
    exit 2
    ;;
esac
