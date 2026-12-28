#!/bin/sh
set -e
modprobe libcomposite 2>/dev/null || true
if [ ! -d /sys/kernel/config/usb_gadget ]; then
  mount -t configfs none /sys/kernel/config 2>/dev/null || true
fi
G=/sys/kernel/config/usb_gadget/g1
if [ ! -e "$G/UDC" ] || [ -z "$(cat "$G/UDC" 2>/dev/null)" ]; then
  mkdir -p "$G" "$G/strings/0x409" "$G/configs/c.1/strings/0x409" "$G/functions/acm.usb0" "$G/functions/ncm.usb0"
  echo 0x1d6b > "$G/idVendor"
  echo 0x0104 > "$G/idProduct"
  echo 0x0100 > "$G/bcdDevice"
  echo 0x0200 > "$G/bcdUSB"
  echo 0xef > "$G/bDeviceClass"
  echo 0x02 > "$G/bDeviceSubClass"
  echo 0x01 > "$G/bDeviceProtocol"
  echo "B770A1" > "$G/strings/0x409/serialnumber"
  echo "Coolpad" > "$G/strings/0x409/manufacturer"
  echo "B770 Debian" > "$G/strings/0x409/product"
  echo "ACM + NCM" > "$G/configs/c.1/strings/0x409/configuration"
  echo 500 > "$G/configs/c.1/MaxPower"
  echo 02:1a:11:00:01:00 > "$G/functions/ncm.usb0/dev_addr"
  echo 02:1a:11:00:01:01 > "$G/functions/ncm.usb0/host_addr"
  ln -sf "$G/functions/acm.usb0" "$G/configs/c.1/acm.usb0"
  ln -sf "$G/functions/ncm.usb0" "$G/configs/c.1/ncm.usb0"
  UDC=$(ls /sys/class/udc 2>/dev/null | head -n 1)
  if [ -n "$UDC" ]; then
    echo "$UDC" > "$G/UDC"
  fi
fi

n=0
while [ $n -lt 20 ] && [ ! -e /sys/class/net/usb0 ]; do
  sleep 0.25
  n=$((n + 1))
done
if [ -e /sys/class/net/usb0 ]; then
  ip link set usb0 up
  ip addr replace 192.168.42.2/24 dev usb0
  mkdir -p /run/b770-usb
  exec /usr/sbin/dnsmasq \
    --keep-in-foreground \
    --interface=usb0 \
    --bind-interfaces \
    --port=0 \
    --pid-file=/run/b770-usb/dnsmasq.pid \
    --dhcp-leasefile=/run/b770-usb/dnsmasq.leases \
    --dhcp-range=192.168.42.10,192.168.42.50,255.255.255.0,12h \
    --dhcp-option=3 \
    --dhcp-option=6
fi
sleep infinity
