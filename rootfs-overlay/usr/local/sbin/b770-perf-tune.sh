#!/bin/sh
set -u

write_if_exists() {
    [ -w "$1" ] && printf '%s\n' "$2" > "$1" || true
}

# Balanced schedutil ramp-up and allow lowest CPU OPP (200 MHz) for lower idle/sleep power
write_if_exists /sys/devices/system/cpu/cpufreq/schedutil/rate_limit_us 2000
write_if_exists /sys/devices/system/cpu/cpufreq/policy0/scaling_min_freq 200000

# Allow Adreno 306 GPU to scale down to 19.2 MHz instead of pinning at max 400 MHz
write_if_exists /sys/devices/platform/soc@0/1c00000.gpu/devfreq/1c00000.gpu/min_freq 19200000

# Modest eMMC readahead bump for smoother app loading
write_if_exists /sys/block/mmcblk0/queue/read_ahead_kb 256
