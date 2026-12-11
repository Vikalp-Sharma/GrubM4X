#!/usr/bin/env bash
. /usr/lib/tuned/functions

start() {
  if [ -x /usr/local/bin/m4x-perf ]; then
    /usr/local/bin/m4x-perf apply
  fi
  return 0
}

stop() {
  # Only restore when actively switching away from M4X (`$1 != "shutdown"`)
  if [ "${1:-}" != "shutdown" ] && [ -x /usr/local/bin/m4x-perf ]; then
    /usr/local/bin/m4x-perf restore
  fi
  return 0
}

verify() {
  if [ -f /etc/tuned/m4x-mode.enabled ]; then
    local mp nt
    mp="$(cat /sys/devices/system/cpu/intel_pstate/min_perf_pct 2>/dev/null || echo 100)"
    nt="$(cat /sys/devices/system/cpu/intel_pstate/no_turbo 2>/dev/null || echo 0)"
    [ "${mp}" = "100" ] && [ "${nt}" = "0" ]
  fi
}

process "$@"
