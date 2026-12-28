# 编译指南（全流程可复现）

所有构建脚本默认在 **Debian 13 (`trixie`) / Ubuntu 24.04+** 主机或 WSL2 Debian 环境中运行。

## 1. 构建环境准备

```bash
sudo dpkg --add-architecture arm64
sudo apt-get update
sudo apt-get install -y \
  git build-essential bc bison flex libssl-dev kmod cpio gzip \
  device-tree-compiler mkbootimg python3 quilt devscripts \
  gcc-aarch64-linux-gnu g++-aarch64-linux-gnu gcc-arm-none-eabi \
  mmdebstrap qemu-user-static dosfstools e2fsprogs
```

> 若要在主机拉取 `libcamera` / `pipewire` 源码编译用户态相机组件，请确保 `/etc/apt/sources.list` 启用了 `deb-src` 源及 `trixie-backports`（提供 `libcamera 0.8.0-4~bpo13+1`）。

---

## 2. 构建 `lk2nd` 二级引导

```bash
./scripts/build-lk2nd.sh
```
- 产出文件：`out/lk2nd-b770-boot.img` 与 `out/lk2nd-b770-recovery.img`
- 默认会自动用 `scripts/mkcoolpad_qcdt.py wrap` 封装 Coolpad 52 字节 QCDT v3 表头；若你有自己的原厂 `boot.img`，也可指定：
  ```bash
  STOCK_BOOT_IMG=/path/to/stock_boot.img ./scripts/build-lk2nd.sh
  ```

---

## 3. 构建主线 Linux 内核、DTB 与模块

```bash
./scripts/build-kernel.sh
```
- 自动拉取 `msm8916-mainline/linux` (`wip/msm8916/7.0`, commit `ea3a5c52f`)，按序打入 `kernel/patches/0001`–`0010` 补丁，使用 `kernel/config/coolpad_b770.config`（也可自行核对 `kernel/config/coolpad_b770_defconfig`）交叉编译。
- 产出文件：
  - `out/vmlinuz`
  - `out/msm8916-coolpad-b770.dtb`
  - `out/modules/lib/modules/7.0.0-msm8916-...`

---

## 4. 构建 Initramfs

```bash
./scripts/build-initramfs.sh
```
- 使用 `busybox-static:arm64` + `initramfs/init` + 静态编译的 `reboot_rec` 生成 `out/initrd.img`。
- 正常启动会从 `root=/dev/mmcblk0p32` 执行 `switch_root`；在 `extlinux.conf` 追加 `b770.rescue` 参数则强制停留在 BusyBox USB NCM/ACM/Telnet 救援壳（IP `192.168.42.2`）。

---

## 5. 提取闭源固件（可选但 Wi-Fi/BT/Venus 必需）

详见 [firmware/README.md](../firmware/README.md)：
```bash
./scripts/extract-firmware.sh --modem-dir /path/to/stock_modem/image --vendor-fw-dir /path/to/stock_system/vendor/firmware
```
输出会放入 `out/firmware/lib/firmware/`，可供后续镜像打包脚本自动打入。

---

## 6. 编译用户态相机增强包 (`libcamera 0.8.0` + `libspa-libcamera.so`)

```bash
./scripts/build-camera-userspace.sh
```
- 产出：
  - `out/camera-debs/*.deb`（定制 `libcamera0.8`、`libcamera-ipa`、`libcamera-tools`、`libcamera-v4l2`、`gstreamer1.0-libcamera`）
  - `out/libspa-libcamera.so`（适配 `pipewire 1.4.2` 与 `libcamera 0.8.0` 的 SPA 插件，含数组控件防崩溃、720p 协商上限及 62 ms 取景节流）

---

## 7. 构建完整 Debian 13 Phosh 镜像

```bash
sudo ./scripts/build-debian-rootfs.sh
```
- 会自动聚合前面步产生的 `out/vmlinuz`、`out/msm8916-coolpad-b770.dtb`、`out/initrd.img`、`out/modules`、`out/firmware`、`out/camera-debs`、`out/libspa-libcamera.so` 与 `rootfs-overlay/`，并在内部编译安装 `libgsd-power-no-als.so`。
- 可选环境变量：
  - `DEBIAN_MIRROR=https://mirrors.tuna.tsinghua.edu.cn/debian`（按需加速下载）
  - `TARGET_USER=admin` / `TARGET_PASS=admin`（**首次开机后请立即用 `passwd` 修改默认密码并更换 SSH 密钥！**）
- 最终产出：`out/b770-boot.ext2.gz` 与 `out/b770-root.ext4.gz`。
