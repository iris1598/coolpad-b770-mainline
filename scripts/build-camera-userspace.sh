#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Cross-build Coolpad B770 patched libcamera 0.8.0 Debian packages (.deb) and
# compatible PipeWire 1.4.2 SPA plugin (libspa-libcamera.so) for arm64.
#
# Recommended environment: Debian 13 (trixie) build host/container with
# arm64 multiarch enabled (`dpkg --add-architecture arm64`).
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
WORK_DIR="${WORK_DIR:-$ROOT_DIR/build/camera}"
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out}"

mkdir -p "$WORK_DIR" "$OUT_DIR/camera-debs"

echo "[1/3] Fetching and patching libcamera 0.8.0-4~bpo13+1..."
mkdir -p "$WORK_DIR/libcamera"
cd "$WORK_DIR/libcamera"
if ! find . -maxdepth 1 -type d -name 'libcamera-*' | grep -q .; then
    apt-get source libcamera
fi
LIBCAM_DIR="$(find . -maxdepth 1 -type d -name 'libcamera-*' | head -n 1)"
cp "$ROOT_DIR/userspace/camera/libcamera-0.8.0/b770-camera-support.patch" "$LIBCAM_DIR/debian/patches/"
grep -qxF "b770-camera-support.patch" "$LIBCAM_DIR/debian/patches/series" || \
    echo "b770-camera-support.patch" >> "$LIBCAM_DIR/debian/patches/series"

(
    cd "$LIBCAM_DIR"
    export QUILT_PATCHES=debian/patches
    quilt push -a || true
    dch -l "+b770." "Add Coolpad B770 OV8856/GC2355 helpers and SoftISP YAML adjust defaults." || true
    DEB_BUILD_OPTIONS=nocheck dpkg-buildpackage -aarm64 -B -uc -us -d
)

cp "$WORK_DIR/libcamera/"*b770*.deb "$OUT_DIR/camera-debs/"

echo "[2/3] Building PipeWire 1.4.2 SPA libcamera plugin against libcamera 0.8.0..."
mkdir -p "$WORK_DIR/pipewire" "$WORK_DIR/spa-out"
cd "$WORK_DIR/pipewire"
if ! find . -maxdepth 1 -type d -name 'pipewire-*' | grep -q .; then
    apt-get source pipewire
fi
PW_DIR="$(find . -maxdepth 1 -type d -name 'pipewire-*' | head -n 1)"
patch -d "$PW_DIR" -p1 -N < "$ROOT_DIR/userspace/camera/pipewire-1.4.2-spa/spa-libcamera-0.8-b770.patch" || true

LIBCAM_STAGE="$WORK_DIR/libcam-dev-stage"
rm -rf "$LIBCAM_STAGE"
for deb in "$OUT_DIR/camera-debs"/libcamera0.8_*.deb "$OUT_DIR/camera-debs"/libcamera-dev_*.deb; do
    dpkg-deb -x "$deb" "$LIBCAM_STAGE"
done

SPA_SRC="$PW_DIR/spa/plugins/libcamera"
INC_FLAGS=(
    "-I$PW_DIR/spa/include"
    "-I$LIBCAM_STAGE/usr/include/libcamera"
    "-I$LIBCAM_STAGE/usr/include"
)

for src in libcamera-manager.cpp libcamera-device.cpp libcamera-source.cpp; do
    aarch64-linux-gnu-g++ -std=c++20 -O2 -fPIC -Wall "${INC_FLAGS[@]}" \
        -c "$SPA_SRC/$src" -o "$WORK_DIR/spa-out/${src%.cpp}.o"
done
aarch64-linux-gnu-gcc -O2 -fPIC -Wall "${INC_FLAGS[@]}" \
    -c "$SPA_SRC/libcamera.c" -o "$WORK_DIR/spa-out/libcamera.o"

aarch64-linux-gnu-g++ -shared -Wl,-soname,libspa-libcamera.so \
    "$WORK_DIR/spa-out"/*.o \
    -L"$LIBCAM_STAGE/usr/lib/aarch64-linux-gnu" \
    -lcamera -lcamera-base -lpthread \
    -o "$OUT_DIR/libspa-libcamera.so"

echo "[3/3] Built camera deliverables:"
ls -lh "$OUT_DIR/camera-debs/"*.deb "$OUT_DIR/libspa-libcamera.so"
