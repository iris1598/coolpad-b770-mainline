#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Clone msm8916-mainline Linux, apply Coolpad B770 patches, and cross-compile
# vmlinuz, msm8916-coolpad-b770.dtb, and out-of-tree modules.
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$ROOT_DIR/build/kernel}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out}"
LINUX_REPO="${LINUX_REPO:-https://github.com/msm8916-mainline/linux.git}"
LINUX_BRANCH="$(awk -F': ' '/^Branch:/{print $2}' "$ROOT_DIR/kernel/UPSTREAM.txt")"
LINUX_COMMIT="$(awk -F': ' '/^Base commit:/{print $2}' "$ROOT_DIR/kernel/UPSTREAM.txt")"
MAKE_JOBS="${MAKE_JOBS:-$(nproc)}"

mkdir -p "$WORK_DIR" "$OUT_DIR"

SRC_DIR="$WORK_DIR/src"
if [ ! -d "$SRC_DIR/.git" ]; then
    git clone --branch "$LINUX_BRANCH" --single-branch --depth=1 "$LINUX_REPO" "$SRC_DIR" || \
        git clone "$LINUX_REPO" "$SRC_DIR"
fi

if ! git -C "$SRC_DIR" cat-file -e "${LINUX_COMMIT}^{commit}" 2>/dev/null; then
    git -C "$SRC_DIR" fetch origin "$LINUX_BRANCH"
fi
git -C "$SRC_DIR" checkout --force "$LINUX_COMMIT"
git -C "$SRC_DIR" clean -fdx

echo "[1/4] Applying Coolpad B770 kernel patch series..."
for pf in "$ROOT_DIR"/kernel/patches/0*.patch; do
    echo "  -> $(basename "$pf")"
    git -C "$SRC_DIR" apply "$pf"
done

echo "[2/4] Configuring kernel from kernel/config/coolpad_b770.config..."
cp "$ROOT_DIR/kernel/config/coolpad_b770.config" "$SRC_DIR/.config"
make -C "$SRC_DIR" ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu- olddefconfig

echo "[3/4] Compiling Image.gz, DTB, and modules..."
make -C "$SRC_DIR" -j"$MAKE_JOBS" \
    ARCH=arm64 \
    CROSS_COMPILE=aarch64-linux-gnu- \
    Image.gz qcom/msm8916-coolpad-b770.dtb modules

echo "[4/4] Installing artifacts to $OUT_DIR..."
cp "$SRC_DIR/arch/arm64/boot/Image.gz" "$OUT_DIR/vmlinuz"
cp "$SRC_DIR/arch/arm64/boot/dts/qcom/msm8916-coolpad-b770.dtb" "$OUT_DIR/msm8916-coolpad-b770.dtb"

MOD_DIR="$OUT_DIR/modules"
rm -rf "$MOD_DIR"
make -C "$SRC_DIR" \
    ARCH=arm64 \
    CROSS_COMPILE=aarch64-linux-gnu- \
    INSTALL_MOD_PATH="$MOD_DIR" \
    modules_install

echo "Done:"
ls -lh "$OUT_DIR/vmlinuz" "$OUT_DIR/msm8916-coolpad-b770.dtb"
echo "Modules installed under: $MOD_DIR/lib/modules/"
