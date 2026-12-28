#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build Coolpad B770 lk2nd images (normal boot + forced fastboot recovery),
# wrapped with Coolpad's custom 52-byte QCDT v3 header for stock aboot.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$ROOT_DIR/build/lk2nd}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out}"
LK2ND_REPO="${LK2ND_REPO:-https://github.com/msm8916-mainline/lk2nd.git}"
LK2ND_COMMIT="$(awk -F': ' '/^Base commit:/{print $2}' "$ROOT_DIR/lk2nd/UPSTREAM.txt")"
STOCK_BOOT_IMG="${STOCK_BOOT_IMG:-}"
MAKE_JOBS="${MAKE_JOBS:-$(nproc)}"

mkdir -p "$WORK_DIR" "$OUT_DIR"

SRC_DIR="$WORK_DIR/src"
if [ ! -d "$SRC_DIR/.git" ]; then
    git clone "$LK2ND_REPO" "$SRC_DIR"
fi

git -C "$SRC_DIR" fetch origin
git -C "$SRC_DIR" checkout --force "$LK2ND_COMMIT"
git -C "$SRC_DIR" clean -fdx
git -C "$SRC_DIR" apply "$ROOT_DIR/lk2nd/patches/0001-dts-msm8916-add-coolpad-b770.patch"

printf '\x00' > "$WORK_DIR/empty_ramdisk.img"
QCDT_IMG="$WORK_DIR/coolpad_qcdt.img"

echo "[1/4] Building normal boot lk2nd (with bundled Coolpad B770 DTB)..."
BUILD_BOOT="$WORK_DIR/build-boot"
rm -rf "$BUILD_BOOT"
make -C "$SRC_DIR" -j"$MAKE_JOBS" \
    TOOLCHAIN_PREFIX=arm-none-eabi- \
    BOOTLOADER_OUT="$BUILD_BOOT" \
    lk2nd-msm8916

BOOT_DTB="$BUILD_BOOT/build-lk2nd-msm8916/lk2nd/device/dts/msm8916/msm8916-coolpad-b770.dtb"
BOOT_KERNEL="$BUILD_BOOT/build-lk2nd-msm8916/lk.bin-dtb"

echo "[2/4] Preparing Coolpad 52-byte QCDT v3 header..."
if [ -n "$STOCK_BOOT_IMG" ] && [ -f "$STOCK_BOOT_IMG" ]; then
    python3 "$ROOT_DIR/scripts/mkcoolpad_qcdt.py" extract "$STOCK_BOOT_IMG" "$QCDT_IMG"
else
    python3 "$ROOT_DIR/scripts/mkcoolpad_qcdt.py" wrap "$BOOT_DTB" "$QCDT_IMG"
fi

echo "[3/4] Building forced-fastboot recovery lk2nd..."
BUILD_REC="$WORK_DIR/build-recovery"
rm -rf "$BUILD_REC"
echo "DEFINES += LK2ND_FORCE_FASTBOOT=1" >> "$SRC_DIR/lk2nd/rules.mk"
make -C "$SRC_DIR" -j"$MAKE_JOBS" \
    TOOLCHAIN_PREFIX=arm-none-eabi- \
    BOOTLOADER_OUT="$BUILD_REC" \
    lk2nd-msm8916
REC_KERNEL="$BUILD_REC/build-lk2nd-msm8916/lk.bin-dtb"

pack_aboot_image() {
    local kernel_bin="$1"
    local out_img="$2"
    mkbootimg \
        --kernel "$kernel_bin" \
        --ramdisk "$WORK_DIR/empty_ramdisk.img" \
        --dt "$QCDT_IMG" \
        --pagesize 2048 \
        --base 0x80000000 \
        --kernel_offset 0x00008000 \
        --ramdisk_offset 0x01000000 \
        --tags_offset 0x00000100 \
        --cmdline "lk2nd" \
        -o "$out_img"
}

echo "[4/4] Packing boot & recovery lk2nd images..."
pack_aboot_image "$BOOT_KERNEL" "$OUT_DIR/lk2nd-b770-boot.img"
pack_aboot_image "$REC_KERNEL" "$OUT_DIR/lk2nd-b770-recovery.img"

ls -lh "$OUT_DIR/lk2nd-b770-boot.img" "$OUT_DIR/lk2nd-b770-recovery.img"
