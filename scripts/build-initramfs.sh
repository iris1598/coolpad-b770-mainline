#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build Stage 6 Coolpad B770 BusyBox initramfs (supports ext4 root switch_root
# + b770.rescue USB CDC-ACM / CDC-NCM recovery shell at 192.168.42.2).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$ROOT_DIR/build/initramfs}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out}"
BUSYBOX_BIN="${BUSYBOX_BIN:-}"

mkdir -p "$WORK_DIR" "$OUT_DIR"
STAGE="$WORK_DIR/rootfs"
rm -rf "$STAGE"
mkdir -p "$STAGE"/{bin,sbin,etc,proc,sys,dev,newroot,tmp}

if [ -n "$BUSYBOX_BIN" ] && [ -x "$BUSYBOX_BIN" ]; then
    cp "$BUSYBOX_BIN" "$STAGE/bin/busybox"
elif [ -x /usr/arm64-linux-gnu/bin/busybox ]; then
    cp /usr/arm64-linux-gnu/bin/busybox "$STAGE/bin/busybox"
else
    # Fetch arm64 busybox-static .deb from Debian apt cache / archive if not provided
    DL="$WORK_DIR/dl"
    mkdir -p "$DL"
    (cd "$DL" && apt-get download busybox-static:arm64)
    dpkg-deb -x "$DL"/busybox-static_*_arm64.deb "$DL/unpacked"
    cp "$DL/unpacked/bin/busybox" "$STAGE/bin/busybox"
fi
chmod 755 "$STAGE/bin/busybox"

for app in sh ash cat echo mount umount mkdir mknod grep cut basename dd sleep ifconfig ip udhcpd telnetd setsid switch_root ls ps reboot dmesg; do
    ln -sf /bin/busybox "$STAGE/bin/$app"
done
ln -sf /bin/busybox "$STAGE/sbin/init"

aarch64-linux-gnu-gcc -O2 -static -Wall -Wextra \
    -o "$STAGE/bin/reboot_rec" "$ROOT_DIR/initramfs/tools/reboot_rec.c"

cp "$ROOT_DIR/initramfs/init" "$STAGE/init"
chmod 755 "$STAGE/init"
cp "$ROOT_DIR/initramfs/etc/udhcpd.conf" "$STAGE/etc/udhcpd.conf"

# Optionally copy regulatory DB if present on build host
if [ -f /lib/firmware/regulatory.db ]; then
    mkdir -p "$STAGE/lib/firmware"
    cp /lib/firmware/regulatory.db* "$STAGE/lib/firmware/" 2>/dev/null || true
fi

(cd "$STAGE" && find . -print0 | cpio --null -ov --format=newc 2>/dev/null | gzip -9 > "$OUT_DIR/initrd.img")
ls -lh "$OUT_DIR/initrd.img"
