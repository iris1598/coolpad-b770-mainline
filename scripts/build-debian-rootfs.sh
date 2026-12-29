#!/usr/bin/env bash
# SPDX-License-Identifier: MIT
# Build Debian 13 (trixie) arm64 + Phosh rootfs with Coolpad B770 overlay,
# systemd tweaks, UCM2 symlinks, and optional prebuilt modules/camera packages.
#
# Run on Debian/Ubuntu x86_64 host with:
#   sudo apt install debootstrap qemu-user-static dosfstools e2fsprogs
set -euo pipefail

if [ "$(id -u)" -ne 0 ]; then
    echo "Please run as root (needed for chroot & ext4 image generation)." >&2
    exit 1
fi

ROOT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
FSTYPE="$(stat -f -c %T "$ROOT_DIR" 2>/dev/null || echo unknown)"
if [ -z "${WORK_DIR:-}" ]; then
    case "$FSTYPE" in
        ext*|btrfs|xfs|f2fs|zfs) WORK_DIR="$ROOT_DIR/build/rootfs" ;;
        *) WORK_DIR="/var/tmp/b770-rootfs-build" ;;
    esac
fi
OUT_DIR="${OUT_DIR:-$ROOT_DIR/out}"
DEBIAN_MIRROR="${DEBIAN_MIRROR:-https://deb.debian.org/debian}"
SECURITY_MIRROR="${SECURITY_MIRROR:-https://security.debian.org/debian-security}"
TARGET_USER="${TARGET_USER:-admin}"
TARGET_PASS="${TARGET_PASS:-admin}"
ROOT_PASS="${ROOT_PASS:-admin}"
ROOTFS_SIZE="${ROOTFS_SIZE:-2500M}"

ROOTFS="$WORK_DIR/debian-rootfs"
rm -rf "$ROOTFS"
mkdir -p "$ROOTFS" "$OUT_DIR"

echo "[1/6] Bootstrapping Debian 13 (trixie) arm64 base..."
if command -v mmdebstrap >/dev/null 2>&1; then
    mmdebstrap --arch=arm64 --variant=minbase \
        --include="systemd,systemd-sysv,udev,dbus,sudo,openssh-server,locales,ca-certificates" \
        trixie "$ROOTFS" \
        "deb $DEBIAN_MIRROR trixie main contrib non-free non-free-firmware" \
        "deb $DEBIAN_MIRROR trixie-updates main contrib non-free non-free-firmware" \
        "deb $SECURITY_MIRROR trixie-security main contrib non-free non-free-firmware"
else
    debootstrap --arch=arm64 --foreign --variant=minbase \
        --include="systemd,systemd-sysv,udev,dbus,sudo,openssh-server,locales,ca-certificates" \
        trixie "$ROOTFS" "$DEBIAN_MIRROR"
    QEMU_BIN="$(command -v qemu-aarch64-static)"
    cp "$QEMU_BIN" "$ROOTFS/usr/bin/qemu-aarch64-static"
    chroot "$ROOTFS" /debootstrap/debootstrap --second-stage
fi

# Expand mirror variables cleanly in generated sources.list
cat << EOF > "$ROOTFS/etc/apt/sources.list"
deb $DEBIAN_MIRROR trixie main contrib non-free non-free-firmware
deb $DEBIAN_MIRROR trixie-updates main contrib non-free non-free-firmware
deb $DEBIAN_MIRROR trixie-backports main contrib non-free non-free-firmware
deb $SECURITY_MIRROR trixie-security main contrib non-free non-free-firmware
EOF

cat << 'EOF' > "$ROOTFS/usr/sbin/policy-rc.d"
#!/bin/sh
exit 101
EOF
chmod +x "$ROOTFS/usr/sbin/policy-rc.d"

cleanup() {
    rm -f "$ROOTFS/usr/sbin/policy-rc.d"
    umount -lf "$ROOTFS/dev/pts" 2>/dev/null || true
    umount -lf "$ROOTFS/dev" 2>/dev/null || true
    umount -lf "$ROOTFS/proc" 2>/dev/null || true
    umount -lf "$ROOTFS/sys" 2>/dev/null || true
}
trap cleanup EXIT

mount --bind /dev "$ROOTFS/dev"
mount --bind /dev/pts "$ROOTFS/dev/pts"
mount -t proc proc "$ROOTFS/proc"
mount -t sysfs sysfs "$ROOTFS/sys"

echo "[2/6] Installing Phosh desktop, multimedia, networking & optimization packages..."
DEBIAN_FRONTEND=noninteractive chroot "$ROOTFS" apt-get update
DEBIAN_FRONTEND=noninteractive chroot "$ROOTFS" apt-get install -y --no-install-recommends \
    systemd systemd-sysv systemd-resolved initramfs-tools udev dbus sudo openssh-server locales ca-certificates \
    phosh-core phosh-mobile-settings phrog greetd \
    gnome-console epiphany-browser nautilus gnome-text-editor gnome-snapshot \
    fonts-wqy-zenhei fonts-noto-color-emoji \
    libgl1-mesa-dri libegl-mesa0 libgles2 libgbm1 kmscube mesa-utils wlr-randr \
    iio-sensor-proxy feedbackd feedbackd-device-themes upower \
    pipewire-audio pipewire-pulse wireplumber libcanberra-pulse alsa-utils alsa-ucm-conf \
    gstreamer1.0-alsa gstreamer1.0-gl gstreamer1.0-gtk4 gstreamer1.0-libav \
    gstreamer1.0-pipewire gstreamer1.0-plugins-bad gstreamer1.0-plugins-ugly gstreamer1.0-tools \
    libspa-0.2-libcamera v4l-utils yavta libpisp1 \
    network-manager wpasupplicant iw rfkill bluez bluez-obexd \
    dnsmasq wireless-regdb zram-tools earlyoom chrony \
    plymouth plymouth-theme-phosh \
    evtest i2c-tools htop usbutils curl bash-completion

echo "[3/6] Creating user '$TARGET_USER' and configuring groups/locales..."
chroot "$ROOTFS" bash -c "
id '$TARGET_USER' >/dev/null 2>&1 || useradd -m -s /bin/bash -G sudo,video,audio,render,plugdev,netdev,input,bluetooth '$TARGET_USER'
echo '$TARGET_USER:$TARGET_PASS' | chpasswd
echo 'root:$ROOT_PASS' | chpasswd
sed -i 's/^# *en_US.UTF-8/en_US.UTF-8/' /etc/locale.gen
locale-gen
mkdir -p '/home/$TARGET_USER/.config/autostart' '/home/$TARGET_USER/.config/systemd/user/default.target.wants'
chown -R '$TARGET_USER:$TARGET_USER' '/home/$TARGET_USER'
"

echo "[4/6] Applying rootfs-overlay, compiling userspace shims & installing prebuilt assets..."
cp -r --no-preserve=ownership,mode "$ROOT_DIR/rootfs-overlay/." "$ROOTFS/"
python3 - "$ROOT_DIR/rootfs-overlay" "$ROOTFS" << 'PY'
import os, sys
src, dst = sys.argv[1], sys.argv[2]
for r, dirs, files in os.walk(src):
    rel = os.path.relpath(r, src)
    dr = dst if rel == "." else os.path.join(dst, rel)
    os.chown(dr, 0, 0)
    os.chmod(dr, 0o755)
    for fn in files:
        p = os.path.join(dr, fn)
        os.chown(p, 0, 0)
        is_exec = dr.endswith(("/usr/local/bin", "/usr/local/sbin"))
        os.chmod(p, 0o755 if is_exec else 0o644)
PY
# Set rootfs permissions cleanly on overlaid directories
chmod 750 "$ROOTFS/etc/polkit-1/rules.d" 2>/dev/null || true

aarch64-linux-gnu-gcc -O2 -Wall -Wextra -fPIC -shared \
    -o "$ROOTFS/usr/local/lib/libgsd-power-no-als.so" \
    "$ROOT_DIR/userspace/tools/libgsd_power_no_als.c" -ldl
chmod 644 "$ROOTFS/usr/local/lib/libgsd-power-no-als.so"

[ -d "$OUT_DIR/modules/lib/modules" ] && cp -r --no-preserve=ownership "$OUT_DIR/modules/lib/modules/." "$ROOTFS/lib/modules/"
[ -f "$OUT_DIR/vmlinuz" ] && install -m 644 "$OUT_DIR/vmlinuz" "$ROOTFS/boot/vmlinuz"
[ -f "$OUT_DIR/msm8916-coolpad-b770.dtb" ] && install -m 644 "$OUT_DIR/msm8916-coolpad-b770.dtb" "$ROOTFS/boot/msm8916-coolpad-b770.dtb"
[ -f "$OUT_DIR/initrd.img" ] && install -m 644 "$OUT_DIR/initrd.img" "$ROOTFS/boot/initrd.img"
[ -d "$OUT_DIR/firmware/lib/firmware" ] && cp -a "$OUT_DIR/firmware/lib/firmware/." "$ROOTFS/lib/firmware/"

if ls "$OUT_DIR/camera-debs"/*.deb >/dev/null 2>&1; then
    mkdir -p "$ROOTFS/tmp/cam-debs"
    for deb in "$OUT_DIR/camera-debs"/*.deb; do
        case "$deb" in
            *-dev_*.deb|*-dbgsym_*.deb) ;;
            *) cp "$deb" "$ROOTFS/tmp/cam-debs/" ;;
        esac
    done
    DEBIAN_FRONTEND=noninteractive chroot "$ROOTFS" bash -c 'apt-get install -y /tmp/cam-debs/*.deb'
    rm -rf "$ROOTFS/tmp/cam-debs"
fi
if [ -f "$OUT_DIR/libspa-libcamera.so" ]; then
    chroot "$ROOTFS" dpkg-divert --local --rename --add /usr/lib/aarch64-linux-gnu/spa-0.2/libcamera/libspa-libcamera.so || true
    install -m 755 "$OUT_DIR/libspa-libcamera.so" "$ROOTFS/usr/lib/aarch64-linux-gnu/spa-0.2/libcamera/libspa-libcamera.so"
fi

echo "[5/6] Activating Coolpad B770 services, UCM2 symlinks, schemas & clean firstboot..."
chroot "$ROOTFS" bash -c "
set -e
systemctl set-default graphical.target
systemctl enable \
    b770-audio-init.service \
    b770-firstboot-ssh.service \
    b770-perf-tune.service \
    b770-resize-root.service \
    b770-usb-gadget.service \
    b770-zram.service \
    earlyoom.service \
    greetd.service \
    NetworkManager.service \
    bluetooth.service \
    ssh.service

systemctl mask \
    getty@tty1.service \
    apt-daily.service apt-daily-upgrade.service \
    e2scrub_reap.service zramswap.service alsa-utils.service
systemctl disable apt-daily.timer apt-daily-upgrade.timer e2scrub_all.timer 2>/dev/null || true

mkdir -p /etc/systemd/user/graphical-session.target.wants /etc/systemd/user/default.target.wants
ln -sf /etc/systemd/user/b770-auto-brightness.service /etc/systemd/user/graphical-session.target.wants/b770-auto-brightness.service
ln -sf /usr/lib/systemd/user/obex.service /etc/systemd/user/default.target.wants/obex.service

# Keep Bluetooth controller off at boot until toggled on in Settings (saves idle/suspend power)
if [ -f /etc/bluetooth/main.conf ]; then
    sed -i 's/^#\?AutoEnable=.*/AutoEnable=false/' /etc/bluetooth/main.conf
fi

# Prevent _greetd user session from mounting external/stock partitions
sudo -u _greetd dbus-run-session -- gsettings set org.gnome.desktop.media-handling automount false 2>/dev/null || true
sudo -u _greetd dbus-run-session -- gsettings set org.gnome.desktop.media-handling automount-open false 2>/dev/null || true

# Reduce background services in primary desktop user session
for d in localsearch-3.desktop org.gnome.Evolution-alarm-notify.desktop sm.puri.Chatty-daemon.desktop; do
    printf '[Desktop Entry]\nHidden=true\n' > '/home/$TARGET_USER/.config/autostart/'\"\$d\"
done
mkdir -p '/home/$TARGET_USER/.config/systemd/user'
for u in localsearch-3.service org.gnome.SettingsDaemon.PrintNotifications.service org.gnome.SettingsDaemon.Sharing.service org.gnome.SettingsDaemon.Smartcard.service org.gnome.SettingsDaemon.Wacom.service org.gnome.SettingsDaemon.Wwan.service; do
    ln -sf /dev/null '/home/$TARGET_USER/.config/systemd/user/'\"\$u\"
done
chown -R '$TARGET_USER:$TARGET_USER' '/home/$TARGET_USER/.config'

# UCM2 symlinks matching board compatible/model
mkdir -p /usr/share/alsa/ucm2/conf.d/coolpad-b770 /usr/share/alsa/ucm2/conf.d/qcom-apq8016-sbc
ln -sf ../../Qualcomm/coolpad-b770/coolpad-b770.conf /usr/share/alsa/ucm2/conf.d/coolpad-b770/coolpad-b770.conf
ln -sf ../../Qualcomm/coolpad-b770/coolpad-b770.conf /usr/share/alsa/ucm2/conf.d/qcom-apq8016-sbc/coolpad-b770.conf
ln -sf ../../Qualcomm/coolpad-b770/coolpad-b770.conf /usr/share/alsa/ucm2/conf.d/qcom-apq8016-sbc/qcom-apq8016-sbc.conf

glib-compile-schemas /usr/share/glib-2.0/schemas
systemd-hwdb update
getent group polkitd >/dev/null 2>&1 && chown root:polkitd /etc/polkit-1/rules.d && chmod 750 /etc/polkit-1/rules.d
[ -d /lib/modules ] && chown -R root:root /lib/modules && for kv in /lib/modules/*; do [ -d \"\$kv\" ] && depmod -a \"\$(basename \"\$kv\")\"; done

# Scrub per-device machine-id & ssh host keys so every flash generates fresh identities
rm -f /etc/ssh/ssh_host_*_key /etc/ssh/ssh_host_*_key.pub
: > /etc/machine-id
rm -f /var/lib/dbus/machine-id
ln -sf /etc/machine-id /var/lib/dbus/machine-id

touch /etc/b770-need-resize
apt-get clean
rm -rf /var/lib/apt/lists/* /tmp/* /var/tmp/*
"

echo "[6/6] Packing boot ext2 and rootfs ext4 images..."
cleanup
trap - EXIT
rm -f "$ROOTFS/usr/bin/qemu-aarch64-static"

BOOT_STAGING="$WORK_DIR/boot-part"
rm -rf "$BOOT_STAGING"
mkdir -p "$BOOT_STAGING"
cp -a "$ROOTFS/boot/." "$BOOT_STAGING/"
rm -rf "$ROOTFS/boot"/*

truncate -s 240M "$WORK_DIR/b770-boot.ext2"
mkfs.ext2 -F -L boot -d "$BOOT_STAGING" "$WORK_DIR/b770-boot.ext2"
gzip -9 -c "$WORK_DIR/b770-boot.ext2" > "$OUT_DIR/b770-boot.ext2.gz"

truncate -s "$ROOTFS_SIZE" "$WORK_DIR/b770-root.ext4"
mkfs.ext4 -F -L rootfs -d "$ROOTFS" "$WORK_DIR/b770-root.ext4"
gzip -9 -c "$WORK_DIR/b770-root.ext4" > "$OUT_DIR/b770-root.ext4.gz"

echo "WARNING: Default user '$TARGET_USER' uses password '$TARGET_PASS'; change it immediately after first boot!"
ls -lh "$OUT_DIR/b770-boot.ext2.gz" "$OUT_DIR/b770-root.ext4.gz"
