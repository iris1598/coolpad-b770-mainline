# Rootfs Overlay (`rootfs-overlay/`)

This tree mirrors target Debian 13 (`trixie`) arm64 filesystem paths installed on Coolpad B770.

## Key Components
- `boot/extlinux/extlinux.conf` — `lk2nd` extlinux entry (`quiet splash` + Plymouth, `/dev/mmcblk0p32` root).
- `etc/udev/hwdb.d/61-b770-touchkeys.hwdb` — Remaps Goodix GT9157 capacitive keys (`menu`, `leftmeta`, `esc`).
- `etc/udev/rules.d/90-b770-ltr559.rules` & `usr/local/bin/b770-auto-brightness` & `etc/systemd/user/org.gnome.SettingsDaemon.Power.service.d/no-als.conf` — Compensates LTR-559 ALS behind dark glass (`0.2s` integration, `96x` gain) and provides smooth adaptive brightness without `gsd-power` conflict.
- `usr/share/alsa/ucm2/Qualcomm/coolpad-b770/` & `usr/local/sbin/b770-audio-init.sh` & `etc/wireplumber/wireplumber.conf.d/` — WCD8916 Speaker/Headphones/Earpiece/Mic routing + Phone Bluetooth role profile (`a2dp_source`, `hfp_ag`).
- `etc/systemd/sleep.conf.d/`, `etc/systemd/logind.conf.d/`, `usr/share/glib-2.0/schemas/99-b770-power.gschema.override` — `s2idle` suspend policy & power button handling (`phosh` / `phrog`).
- `etc/environment`, `etc/environment.d/90-b770-webkit.conf`, `etc/default/earlyoom`, `usr/local/sbin/b770-zram.sh` — `GSK_RENDERER=cairo` (avoids Adreno 306 GPU lockup in GTK4), WebKit GPU compositing + GStreamer decoder ranking (forces H.264/VP8 through Venus), `512 MiB` LZ4 zram, and EarlyOOM tuning.
- `etc/libcamera/configuration.yaml`, `etc/modprobe.d/b770-camera.conf`, `etc/udev/rules.d/90-b770-camera.rules`, `usr/share/libcamera/ipa/softisp/{gc2355,ov8856}.yaml` — 4-thread SoftISP, DW9718S default VCM focus `256`, `dma_heap`/`udmabuf` permissions, and tuned CCM/AWB/Adjust profiles.
- `usr/local/sbin/b770-usb-gadget.sh` — USB ConfigFS `ACM + NCM` (`192.168.42.2/24` + DHCP on `usb0`).

When deploying manually onto an existing rootfs (outside `scripts/build-debian-rootfs.sh`), also run:
- `glib-compile-schemas /usr/share/glib-2.0/schemas`
- `systemd-hwdb update`
- `systemctl enable b770-audio-init b770-perf-tune b770-usb-gadget b770-zram earlyoom`
- Create UCM2 `conf.d` symlinks under `/usr/share/alsa/ucm2/conf.d/{coolpad-b770,qcom-apq8016-sbc}/`.
