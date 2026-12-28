#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Extract non-private Qualcomm/Coolpad proprietary firmware blobs needed on
# Coolpad B770 mainline Linux (WCNSS Wi-Fi/BT, Venus 1.8 VPU, optional MPSS).
#
# NEVER touches personal EFS/NV partitions (modemst1/modemst2/fsg/fsc/persist).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
MODEM_IMG_DIR=""
VENDOR_FW_DIR=""
OUT_FW_DIR="${OUT_FW_DIR:-$ROOT_DIR/out/firmware/lib/firmware}"

usage() {
    cat << EOF
Usage: $0 [--modem-dir <path>] [--vendor-fw-dir <path>] [--out <path>]

  --modem-dir <path>      Directory containing stock /firmware/image files
                          (wcnss.*, mba.mbn, modem.* from stock modem partition)
  --vendor-fw-dir <path>  Directory containing stock /vendor/firmware files
                          (venus.* from stock system/vendor partition)
  --out <path>            Destination /lib/firmware tree (default: out/firmware/lib/firmware)

You can pull those read-only directories from stock Android before flashing Linux,
or loop-mount your backed-up modem/system partitions on Linux.
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --modem-dir) MODEM_IMG_DIR="$2"; shift 2 ;;
        --vendor-fw-dir) VENDOR_FW_DIR="$2"; shift 2 ;;
        --out) OUT_FW_DIR="$2"; shift 2 ;;
        -h|--help) usage; exit 0 ;;
        *) echo "Unknown arg: $1"; usage; exit 1 ;;
    esac
done

mkdir -p "$OUT_FW_DIR/qcom/msm8916" "$OUT_FW_DIR/qcom/venus-1.8" "$OUT_FW_DIR/wlan/prima"

if [ -n "$MODEM_IMG_DIR" ]; then
    echo "Installing WCNSS & Modem firmware from $MODEM_IMG_DIR..."
    cp -v "$MODEM_IMG_DIR"/wcnss.* "$OUT_FW_DIR/qcom/msm8916/"
    for f in mba.mbn modem.mdt modem.b[0-9][0-9]; do
        [ -f "$MODEM_IMG_DIR/$f" ] && cp "$MODEM_IMG_DIR/$f" "$OUT_FW_DIR/qcom/msm8916/"
    done
    # Compatibility symlinks in root /lib/firmware for legacy loaders
    for f in "$OUT_FW_DIR"/qcom/msm8916/wcnss.* "$OUT_FW_DIR"/qcom/msm8916/mba.mbn "$OUT_FW_DIR"/qcom/msm8916/modem.*; do
        [ -f "$f" ] && ln -sf "qcom/msm8916/$(basename "$f")" "$OUT_FW_DIR/$(basename "$f")"
    done
fi

if [ -n "$VENDOR_FW_DIR" ]; then
    echo "Installing Venus 1.8 firmware from $VENDOR_FW_DIR..."
    cp -v "$VENDOR_FW_DIR"/venus.* "$OUT_FW_DIR/qcom/venus-1.8/"
fi

echo "Done. Verify hashes against firmware/SHA256SUMS.txt using:"
echo "  (cd $OUT_FW_DIR && sha256sum -c $ROOT_DIR/firmware/SHA256SUMS.txt --ignore-missing)"
