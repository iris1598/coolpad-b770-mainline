#!/bin/sh
set -u

write_if_exists() {
    [ -w "$1" ] && printf '%s\n' "$2" > "$1" || true
}

# Faster schedutil ramp-up and higher active CPU floor (cpuidle WFI/cpu-sleep-0 still gates idle)
write_if_exists /sys/devices/system/cpu/cpufreq/schedutil/rate_limit_us 500
write_if_exists /sys/devices/system/cpu/cpufreq/policy0/scaling_min_freq 400000

# Keep active Adreno 306 GPU at 400 MHz (runtime PM still gates GPU off after 66ms idle)
write_if_exists /sys/devices/platform/soc@0/1c00000.gpu/devfreq/1c00000.gpu/min_freq 400000000

# Modest eMMC readahead bump for smoother app loading
write_if_exists /sys/block/mmcblk0/queue/read_ahead_kb 256
