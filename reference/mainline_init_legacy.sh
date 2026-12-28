#!/bin/busybox sh
# Coolpad B770 mainline initramfs init:
#   1. mount pseudo filesystems, write boot marker, clear misc BCB
#   2. USB gadget: CDC-ACM (serial console) + CDC-NCM (network over USB)
#   3. if an Alpine rootfs exists on the userdata partition: switch_root into it
#      otherwise: fall back to a busybox shell on the ACM serial port
export PATH=/bin:/sbin:/usr/bin:/usr/sbin
BB=/bin/busybox

$BB mount -t proc proc /proc
$BB mount -t sysfs sysfs /sys
$BB mount -t devtmpfs devtmpfs /dev 2>/dev/null
$BB mkdir -p /dev/pts
$BB mount -t devpts devpts /dev/pts 2>/dev/null

echo "MAINLINE-INIT: hello, uptime=$($BB cat /proc/uptime)" > /dev/kmsg

# pstore (ramoops) from a previous boot, if any
$BB mkdir -p /sys/fs/pstore
$BB mount -t pstore pstore /sys/fs/pstore 2>/dev/null

# Wait up to 30 s for the eMMC block device to show up (mmc_rescan is async)
n=0
while [ $n -lt 60 ] && [ ! -e /sys/class/block/mmcblk0 ]; do
  $BB sleep 0.5
  n=$((n + 1))
done
echo "MAINLINE-INIT: waited $n half-seconds for mmcblk0" > /dev/kmsg

REC=""
MISC=""
USERDATA=""
for d in /sys/class/block/mmcblk0p*; do
  [ -e "$d/uevent" ] || continue
  if $BB grep -q "PARTNAME=recovery" "$d/uevent" 2>/dev/null; then
    REC=/dev/$($BB basename "$d")
  fi
  if $BB grep -q "PARTNAME=misc" "$d/uevent" 2>/dev/null; then
    MISC=/dev/$($BB basename "$d")
  fi
  if $BB grep -q "PARTNAME=userdata" "$d/uevent" 2>/dev/null; then
    USERDATA=/dev/$($BB basename "$d")
  fi
done

if [ -n "$REC" ]; then
  echo "MAINLINE-BOOT-OK uptime=$($BB cat /proc/uptime) kernel=$($BB uname -r)" > /tmp/marker
  $BB dd if=/tmp/marker of="$REC" bs=1 seek=33554432 conv=notrunc 2>/dev/null
  i=0
  for f in /sys/fs/pstore/*; do
    [ -e "$f" ] || continue
    off=$((8448 + i * 64))
    $BB dd if="$f" of="$REC" bs=4096 seek=$off conv=notrunc 2>/dev/null
    i=$((i + 1))
  done
  echo "MAINLINE-INIT: marker written to $REC (pstore files: $i)" > /dev/kmsg
else
  echo "MAINLINE-INIT: recovery partition not found" > /dev/kmsg
fi

if [ -n "$MISC" ]; then
  $BB dd if=/dev/zero of="$MISC" bs=2048 count=1 conv=notrunc 2>/dev/null
  echo "MAINLINE-INIT: misc BCB cleared ($MISC)" > /dev/kmsg
else
  echo "MAINLINE-INIT: misc partition not found" > /dev/kmsg
fi

# ---- USB gadget: CDC-ACM serial + RNDIS network (appear as COM port + NIC on the PC) ----
$BB mkdir -p /sys/kernel/config
$BB mount -t configfs none /sys/kernel/config 2>/dev/null
G=/sys/kernel/config/usb_gadget/g1
$BB mkdir -p $G
echo 0x1d6b > $G/idVendor
echo 0x0104 > $G/idProduct
echo 0x0100 > $G/bcdDevice
echo 0x0200 > $G/bcdUSB
echo 0xef > $G/bDeviceClass
echo 0x02 > $G/bDeviceSubClass
echo 0x01 > $G/bDeviceProtocol
$BB mkdir -p $G/strings/0x409
echo "B770A1" > $G/strings/0x409/serialnumber
echo "Coolpad" > $G/strings/0x409/manufacturer
echo "B770 mainline" > $G/strings/0x409/product
$BB mkdir -p $G/configs/c.1/strings/0x409
echo "ACM serial + NCM" > $G/configs/c.1/strings/0x409/configuration
echo 500 > $G/configs/c.1/MaxPower

$BB mkdir -p $G/functions/acm.usb0
# CDC-NCM: Windows' in-box usbncm.sys binds to USB\Class_02&SubClass_0d&Prot_00
$BB mkdir -p $G/functions/ncm.usb0
echo 02:1a:11:00:01:00 > $G/functions/ncm.usb0/dev_addr
echo 02:1a:11:00:01:01 > $G/functions/ncm.usb0/host_addr

$BB ln -s $G/functions/acm.usb0 $G/configs/c.1/acm.usb0 2>/dev/null
$BB ln -s $G/functions/ncm.usb0 $G/configs/c.1/ncm.usb0 2>/dev/null

UDC=$($BB ls /sys/class/udc 2>/dev/null | $BB head -1)
echo "MAINLINE-INIT: udc=[$UDC]" > /dev/kmsg
if [ -n "$UDC" ]; then
  echo "$UDC" > $G/UDC
fi

# bring up the NCM netdev (usb0)
n=0
while [ $n -lt 20 ] && [ ! -e /sys/class/net/usb0 ]; do
  $BB sleep 0.25
  n=$((n + 1))
done
if [ -e /sys/class/net/usb0 ]; then
  $BB ifconfig usb0 192.168.42.2 netmask 255.255.255.0 up
  echo "MAINLINE-INIT: usb0 up 192.168.42.2/24" > /dev/kmsg
else
  echo "MAINLINE-INIT: usb0 netdev missing" > /dev/kmsg
fi

# ---- Try to switch_root into the Alpine rootfs stored on the userdata partition ----
ROOTDIR=/mnt/b770-rootfs
if [ -n "$USERDATA" ]; then
  $BB mkdir -p /mnt
  if $BB mount -t ext4 -o rw "$USERDATA" /mnt 2>/dev/null; then
    if [ -f /mnt/b770-rootfs.tar.gz ] && [ ! -x $ROOTDIR/bin/busybox ]; then
      echo "MAINLINE-INIT: extracting /mnt/b770-rootfs.tar.gz" > /dev/kmsg
      $BB mkdir -p $ROOTDIR
      $BB tar -xzf /mnt/b770-rootfs.tar.gz -C $ROOTDIR 2>/dev/null
      echo "MAINLINE-INIT: tar rc=$?" > /dev/kmsg
    fi
    if [ -x $ROOTDIR/bin/busybox ] && [ -x $ROOTDIR/sbin/init ]; then
      echo "MAINLINE-INIT: switching root to $ROOTDIR" > /dev/kmsg
      $BB mount --bind $ROOTDIR $ROOTDIR
      $BB mkdir -p $ROOTDIR/proc $ROOTDIR/sys $ROOTDIR/dev $ROOTDIR/run $ROOTDIR/tmp
      $BB mount --move /proc $ROOTDIR/proc
      $BB mount --move /sys $ROOTDIR/sys
      $BB mount --move /dev $ROOTDIR/dev
      exec $BB switch_root $ROOTDIR /sbin/init
    else
      echo "MAINLINE-INIT: no rootfs at $ROOTDIR, falling back to serial shell" > /dev/kmsg
    fi
  else
    echo "MAINLINE-INIT: could not mount $USERDATA" > /dev/kmsg
  fi
fi

# ---- Fallback: serial shell on the ACM gadget ----
$BB sleep 1
if [ -e /dev/ttyGS0 ]; then
  echo "MAINLINE-INIT: ttyGS0 present, starting shell" > /dev/kmsg
  $BB setsid $BB sh -c 'exec /bin/busybox sh -i' < /dev/ttyGS0 > /dev/ttyGS0 2>&1 &
else
  echo "MAINLINE-INIT: ttyGS0 missing" > /dev/kmsg
fi

# Stay alive so the PC side can talk to us; then reboot back to Android.
$BB sleep 600
$BB reboot -f
while true; do $BB sleep 5; $BB reboot -f; done
