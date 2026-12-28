#!/bin/sh
set -e
[ -e /sys/block/zram0 ] || exit 0
swapoff /dev/zram0 2>/dev/null || true
i=0
while [ "$(cat /sys/block/zram0/initstate 2>/dev/null || echo 0)" = "1" ]; do
  echo 1 > /sys/block/zram0/reset 2>/dev/null && break || true
  i=$((i + 1))
  [ "$i" -ge 15 ] && break
  sleep 0.2
done
grep -q '\[lz4\]' /sys/block/zram0/comp_algorithm || echo lz4 > /sys/block/zram0/comp_algorithm
echo 536870912 > /sys/block/zram0/disksize
mkswap -f /dev/zram0
swapon -p 100 /dev/zram0
