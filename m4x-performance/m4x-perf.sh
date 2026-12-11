#!/usr/bin/env bash
set -euo pipefail

FLAG_FILE="/etc/tuned/m4x-mode.enabled"

write_if_diff() {
  local val="$1"
  local path="$2"
  [ -w "${path}" ] || return 0
  local cur=""
  cur="$(cat "${path}" 2>/dev/null || true)"
  if [ "${cur}" != "${val}" ]; then
    printf '%s\n' "${val}" > "${path}" 2>/dev/null || true
  fi
}

apply_max() {
  mkdir -p /etc/tuned
  touch "${FLAG_FILE}"

  # 1. CPU max performance (Intel P-State + governors + EPP + EPB)
  local pstate="/sys/devices/system/cpu/intel_pstate"
  if [ -d "${pstate}" ]; then
    write_if_diff "0" "${pstate}/no_turbo"
    write_if_diff "1" "${pstate}/hwp_dynamic_boost"
    write_if_diff "100" "${pstate}/max_perf_pct"
    write_if_diff "100" "${pstate}/min_perf_pct"
  fi

  for g in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
    write_if_diff "performance" "$g"
  done
  for epp in /sys/devices/system/cpu/cpu*/cpufreq/energy_performance_preference; do
    write_if_diff "performance" "$epp"
  done
  for b in /sys/devices/system/cpu/cpu*/cpufreq/energy_performance_bias; do
    write_if_diff "0" "$b"
  done
  if command -v cpupower >/dev/null 2>&1; then
    cpupower set -b 0 >/dev/null 2>&1 || true
  fi

  # 2. Force all ACPI Fan cooling stages & thermal ceiling to MAX + raise RAPL PL1/PL2
  for tz in /sys/class/thermal/thermal_zone*; do
    [ -e "${tz}/type" ] || continue
    if [ "$(cat "${tz}/type" 2>/dev/null || true)" = "acpitz" ] && [ -w "${tz}/policy" ]; then
      if grep -qw "user_space" "${tz}/available_policies" 2>/dev/null; then
        write_if_diff "user_space" "${tz}/policy"
      fi
    fi
  done

  for cd in /sys/class/thermal/cooling_device*; do
    [ -e "${cd}/type" ] || continue
    local ctype max_st
    ctype="$(cat "${cd}/type" 2>/dev/null || true)"
    case "${ctype}" in
      Fan)
        max_st="$(cat "${cd}/max_state" 2>/dev/null || echo 1)"
        write_if_diff "${max_st}" "${cd}/cur_state"
        ;;
      "TCC Offset")
        write_if_diff "0" "${cd}/cur_state"
        ;;
      intel_powerclamp)
        write_if_diff "0" "${cd}/cur_state"
        ;;
    esac
  done

  # Probe HP/laptop hwmon PWM full-speed if driver supports it cleanly
  for pwm_en in /sys/class/hwmon/hwmon*/pwm*_enable; do
    [ -w "${pwm_en}" ] || continue
    local hname=""
    hname="$(cat "$(dirname "${pwm_en}")/name" 2>/dev/null || true)"
    case "${hname}" in
      *hp*|*victus*|*omen*|*asus*|*dell*)
        printf '0\n' > "${pwm_en}" 2>/dev/null || true
        ;;
    esac
  done

  for rapl in /sys/class/powercap/intel-rapl:0 /sys/class/powercap/intel-rapl-mmio:0; do
    if [ -d "${rapl}" ]; then
      write_if_diff "25000000" "${rapl}/constraint_0_power_limit_uw"
      write_if_diff "44000000" "${rapl}/constraint_1_power_limit_uw"
    fi
  done

  # Stop Intel Low Power Mode Daemon if active
  if systemctl is-active --quiet intel_lpmd.service 2>/dev/null; then
    systemctl stop intel_lpmd.service >/dev/null 2>&1 || true
  fi

  # 3. Max Intel i915 & AMD Radeon GPU performance
  for card in /sys/class/drm/card*; do
    [ -d "${card}" ] || continue
    if [ -r "${card}/gt_RP0_freq_mhz" ] && [ -w "${card}/gt_min_freq_mhz" ]; then
      local rp0
      rp0="$(cat "${card}/gt_RP0_freq_mhz" 2>/dev/null || true)"
      if [ -n "${rp0}" ]; then
        write_if_diff "${rp0}" "${card}/gt_max_freq_mhz"
        write_if_diff "${rp0}" "${card}/gt_boost_freq_mhz"
        write_if_diff "${rp0}" "${card}/gt_min_freq_mhz"
      fi
    fi
    if [ -w "${card}/device/power_dpm_state" ]; then
      write_if_diff "performance" "${card}/device/power_dpm_state"
    fi
    if [ -w "${card}/device/power_dpm_force_performance_level" ]; then
      write_if_diff "high" "${card}/device/power_dpm_force_performance_level"
    fi
  done

  # 4. Storage, PCIe, USB, Audio, and Wi-Fi zero power-saving
  for pol in /sys/class/scsi_host/host*/link_power_management_policy; do
    write_if_diff "max_performance" "${pol}"
  done

  for q in /sys/block/sd*/queue /sys/block/nvme*/queue; do
    [ -d "${q}" ] || continue
    local rota="1"
    rota="$(cat "${q}/rotational" 2>/dev/null || echo 1)"
    if [ -w "${q}/scheduler" ]; then
      if [ "${rota}" = "0" ]; then
        if grep -qw "mq-deadline" "${q}/scheduler" 2>/dev/null && ! grep -qw "\[mq-deadline\]" "${q}/scheduler" 2>/dev/null; then
          printf 'mq-deadline\n' > "${q}/scheduler" 2>/dev/null || true
        elif grep -qw "none" "${q}/scheduler" 2>/dev/null && ! grep -qw "\[none\]" "${q}/scheduler" 2>/dev/null && ! grep -qw "mq-deadline" "${q}/scheduler" 2>/dev/null; then
          printf 'none\n' > "${q}/scheduler" 2>/dev/null || true
        fi
      else
        if grep -qw "bfq" "${q}/scheduler" 2>/dev/null && ! grep -qw "\[bfq\]" "${q}/scheduler" 2>/dev/null; then
          printf 'bfq\n' > "${q}/scheduler" 2>/dev/null || true
        fi
      fi
    fi
    write_if_diff "4096" "${q}/read_ahead_kb"
    write_if_diff "256" "${q}/nr_requests"
  done

  for ctrl in /sys/bus/pci/devices/*/power/control /sys/bus/usb/devices/*/power/control; do
    write_if_diff "on" "${ctrl}"
  done

  if [ -w /sys/module/pcie_aspm/parameters/policy ]; then
    write_if_diff "performance" /sys/module/pcie_aspm/parameters/policy
  fi

  write_if_diff "0" /sys/module/snd_hda_intel/parameters/power_save
  write_if_diff "N" /sys/module/snd_hda_intel/parameters/power_save_controller

  if command -v iw >/dev/null 2>&1; then
    for wdev in $(iw dev 2>/dev/null | awk '$1=="Interface"{print $2}'); do
      iw dev "${wdev}" set power_save off >/dev/null 2>&1 || true
    done
  fi
}

restore_auto() {
  rm -f "${FLAG_FILE}"

  for tz in /sys/class/thermal/thermal_zone*; do
    [ -e "${tz}/type" ] || continue
    if [ "$(cat "${tz}/type" 2>/dev/null || true)" = "acpitz" ] && [ -w "${tz}/policy" ]; then
      if grep -qw "step_wise" "${tz}/available_policies" 2>/dev/null; then
        write_if_diff "step_wise" "${tz}/policy"
      fi
    fi
  done

  for cd in /sys/class/thermal/cooling_device*; do
    [ -e "${cd}/type" ] || continue
    case "$(cat "${cd}/type" 2>/dev/null || true)" in
      Fan) write_if_diff "0" "${cd}/cur_state" ;;
      "TCC Offset") write_if_diff "5" "${cd}/cur_state" ;;
    esac
  done

  for pwm_en in /sys/class/hwmon/hwmon*/pwm*_enable; do
    [ -w "${pwm_en}" ] || continue
    printf '2\n' > "${pwm_en}" 2>/dev/null || true
  done

  for rapl in /sys/class/powercap/intel-rapl:0 /sys/class/powercap/intel-rapl-mmio:0; do
    if [ -d "${rapl}" ]; then
      write_if_diff "15000000" "${rapl}/constraint_0_power_limit_uw"
      write_if_diff "35000000" "${rapl}/constraint_1_power_limit_uw"
    fi
  done

  for card in /sys/class/drm/card*; do
    [ -d "${card}" ] || continue
    if [ -r "${card}/gt_RPn_freq_mhz" ] && [ -w "${card}/gt_min_freq_mhz" ]; then
      write_if_diff "$(cat "${card}/gt_RPn_freq_mhz")" "${card}/gt_min_freq_mhz"
    fi
    write_if_diff "balanced" "${card}/device/power_dpm_state"
    write_if_diff "auto" "${card}/device/power_dpm_force_performance_level"
  done
}

show_status() {
  echo "=== M4X Performance Mode Status ==="
  echo "Mode flag  : $( [ -f "${FLAG_FILE}" ] && echo 'ENABLED' || echo 'disabled' )"
  echo "TuneD      : $(tuned-adm active 2>/dev/null | sed 's/Current active profile: //')"
  echo "CPU PState : min=$(cat /sys/devices/system/cpu/intel_pstate/min_perf_pct 2>/dev/null || echo '?')% max=$(cat /sys/devices/system/cpu/intel_pstate/max_perf_pct 2>/dev/null || echo '?')% no_turbo=$(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null || echo '?') gov=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null || echo '?') epp=$(cat /sys/devices/system/cpu/cpu0/cpufreq/energy_performance_preference 2>/dev/null || echo '?')"
  echo "RAPL PL1/2 : $(cat /sys/class/powercap/intel-rapl:0/constraint_0_power_limit_uw 2>/dev/null || echo '?') uW / $(cat /sys/class/powercap/intel-rapl:0/constraint_1_power_limit_uw 2>/dev/null || echo '?') uW"
  local fans=""
  for cd in /sys/class/thermal/cooling_device*; do
    [ -e "${cd}/type" ] || continue
    local t
    t="$(cat "${cd}/type" 2>/dev/null || true)"
    if [ "${t}" = "Fan" ] || [ "${t}" = "TCC Offset" ]; then
      fans="${fans} $(basename "${cd}")(${t})=$(cat "${cd}/cur_state" 2>/dev/null)/$(cat "${cd}/max_state" 2>/dev/null)"
    fi
  done
  echo "Thermal    :${fans}"
  for card in /sys/class/drm/card*; do
    [ -e "${card}/gt_min_freq_mhz" ] && echo "Intel GPU  : min=$(cat "${card}/gt_min_freq_mhz") act=$(cat "${card}/gt_act_freq_mhz") max=$(cat "${card}/gt_max_freq_mhz") MHz"
    [ -e "${card}/device/power_dpm_force_performance_level" ] && echo "AMD GPU    : state=$(cat "${card}/device/power_dpm_state") level=$(cat "${card}/device/power_dpm_force_performance_level")"
  done
  for h in /sys/class/hwmon/hwmon*; do
    if [ "$(cat "${h}/name" 2>/dev/null || true)" = "coretemp" ]; then
      echo "CPU Temp   : $(( $(cat "${h}/temp1_input") / 1000 )) C"
    fi
  done
}

case "${1:-status}" in
  apply|max|on)
    if [ "${EUID}" -ne 0 ]; then exec sudo -E bash "$0" "$@"; fi
    apply_max
    ;;
  restore|off|auto)
    if [ "${EUID}" -ne 0 ]; then exec sudo -E bash "$0" "$@"; fi
    restore_auto
    ;;
  enable)
    if [ "${EUID}" -ne 0 ]; then exec sudo -E bash "$0" "$@"; fi
    touch "${FLAG_FILE}"
    tuned-adm profile M4X
    systemctl enable --now m4x-perf.service m4x-perf.timer >/dev/null 2>&1 || true
    apply_max
    show_status
    ;;
  disable)
    if [ "${EUID}" -ne 0 ]; then exec sudo -E bash "$0" "$@"; fi
    systemctl disable --now m4x-perf.timer >/dev/null 2>&1 || true
    restore_auto
    tuned-adm profile balanced
    show_status
    ;;
  status)
    show_status
    ;;
  *)
    echo "Usage: $0 {enable|disable|apply|restore|status}" >&2
    exit 2
    ;;
esac
