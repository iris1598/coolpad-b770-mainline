# 刷机、备份、救援与恢复指南

> [!CAUTION]
> **刷机前底线（防变砖）**：
> 1. 任何情况**严禁写入** `aboot` (`mmcblk0p2`)、`sbl1` (`mmcblk0p4`)、`tz`、`rpm`、`hyp`、`modemst1`、`modemst2`、`fsg`、`persist`。
> 2. 务必提前通过 rooted Android `dd` 完整备份 `boot.img`、`recovery.img`、`system.img.gz`、`cache.img.gz`、`persist.img`、`aboot.img`、`devinfo.img`、`misc.img`、`modemst1.img`、`modemst2.img`、`fsg.img` 并妥善离线保管（含唯一 IMEI 与出厂校准）。

---

## 1. 刷入 `lk2nd` 二级引导

Coolpad B770 的原厂 `aboot` 已实测跳过内核签名校验，可直接刷入封装了 Coolpad 52 字节 QCDT 的 `lk2nd` 镜像：

1. 先刷入低风险的 `recovery` 分区验证（失败仍可正常启动原厂 Android）：
   - 在已取得 root 的原厂 Android 中执行：
     ```sh
     dd if=/data/local/tmp/lk2nd-b770-recovery.img of=/dev/block/bootdevice/by-name/recovery bs=4096
     sync
     reboot recovery
     ```
2. 若屏幕亮起 `lk2nd` 界面且 PC 端 `fastboot devices` 可见设备，即可同样写入 `boot` 分区：
   ```powershell
   fastboot flash boot lk2nd-b770-boot.img
   ```

### 进入 `lk2nd` Fastboot 救援菜单的按键组合
- 开机看到 **Coolpad Logo** 时同时按住 **音量加 + 音量减**：直接强制进入 `recovery` 侧的 Fastboot（推荐，最稳定）。
- 开机看到 **Coolpad Logo** 时按住 **音量减**：进入 `boot` 侧 `lk2nd` 菜单。

---

## 2. 刷入主线 Debian Linux (`boot` 与 `rootfs`)

> [!IMPORTANT]
> **绕开 `lk2nd` sparse `FILL` 卡死坑点**：
> `lk2nd` 的 `fastboot flash` 处理含大块 `CHUNK_TYPE_FILL` 的稀疏镜像（如 `2 GiB` 根文件系统）时会逐块 4 KB 写入导致 USB 超时卡死！小镜像（`lk2nd-b770-*.img`、`persist.img`）可直接 `fastboot flash`；大镜像（`b770-boot.ext2.gz`、`b770-root.ext4.gz`）建议用 **纯内存 USB-NCM 救援引导** 写入。

### 推荐刷机流程（USB 网络流式写盘）
1. 进入 `lk2nd` Fastboot。
2. 直接使用 Release 中的纯内存救援镜像从内存引导（不写入 eMMC）：
   ```powershell
   fastboot boot rescue-boot.img
   ```
3. 等待主机识别到 USB **CDC-NCM** 网卡并从 `192.168.42.2` 的 DHCP 获取 IP（`192.168.42.10`–`50`），`telnet 192.168.42.2`（或串口 `ttyGS0`）连接 BusyBox 救援壳。
4. 通过 USB 网络将压缩镜像流式解压写入 eMMC（以下为思路示例，可在救援端 `/bin/busybox nc -l -p 9000 | /bin/busybox gzip -dc > ...` 接收 PC 推流）：
   - `b770-boot.ext2.gz` -> `/dev/mmcblk0p26`（`cache` 分区作为 `/boot`）
   - `b770-root.ext4.gz` -> `/dev/mmcblk0p32`（`userdata` 分区作为 `/`）
   - 执行 `sync` 后重启。
5. 首次启动会自动运行 `b770-resize-root.service` 将 `/` 扩容至完整的 11.2 GiB `userdata` 分区、自动运行 `b770-firstboot-ssh.service` 生成本机唯一 SSH 主机密钥，并直接通过 `Plymouth` 过渡到 `phrog` 图形锁屏。
6. **补充个人提取的高通固件（新刷纯净包必做）**：
   预构建 `b770-root.ext4.gz` **不含**任何高通专有固件，首次开机后通过 USB 网卡 SSH 连上 `192.168.42.2`，把用 [extract-firmware.sh](../scripts/extract-firmware.sh) 从你原厂备份提取出来的 `out/firmware/lib/firmware/*` 复制到手机 `/lib/firmware/` 并重启即可启用 Wi-Fi、蓝牙与 Venus 硬件编解码。

> **安全提醒**：示例配置或脚本中创建的默认用户为 `admin`（默认密码 `admin`），且开启了 USB NCM SSH 服务，请**在首次登录后立即执行 `passwd` 修改密码**并按需配置 SSH 公钥、禁用密码登录。

---

## 3. 单独更新内核、相机优化包或 Overlay

若已运行 Debian，可通过 USB NCM 网卡（`192.168.42.2`）直接更新：

```bash
# 1. 更新内核与设备树
scp vmlinuz msm8916-coolpad-b770.dtb initrd.img admin@192.168.42.2:/tmp/
ssh admin@192.168.42.2 "sudo cp /tmp/vmlinuz /tmp/msm8916-coolpad-b770.dtb /tmp/initrd.img /boot/ && sync"

# 2. 更新相机定制包（解压 Release 中的 b770-camera-opt-arm64.tar.gz 后安装）
tar -xzf b770-camera-opt-arm64.tar.gz
scp -r camera-opt admin@192.168.42.2:/tmp/
ssh admin@192.168.42.2 "sudo apt-get install -y libpisp1 && \
  sudo apt-get install -y /tmp/camera-opt/debs/*b770*.deb && \
  sudo dpkg-divert --local --rename --add /usr/lib/aarch64-linux-gnu/spa-0.2/libcamera/libspa-libcamera.so; \
  sudo install -m 755 /tmp/camera-opt/libspa-libcamera.so /usr/lib/aarch64-linux-gnu/spa-0.2/libcamera/libspa-libcamera.so && \
  sudo install -m 644 /tmp/camera-opt/modules/*.ko /lib/modules/\$(uname -r)/kernel/drivers/media/i2c/ && \
  sudo depmod -a"
```

---

## 4. 恢复原厂 Android

可使用 `scripts/restore-stock-android.ps1` 辅助脚本（或通过纯内存 USB 救援模式手动写回）：
1. 写回 `persist.img` -> `/dev/mmcblk0p25`；
2. 解压写回 `cache.img.gz` -> `/dev/mmcblk0p26`；
3. 解压写回 `system.img.gz` -> `/dev/mmcblk0p31`；
4. `mkfs.ext4 /dev/mmcblk0p32` 清空初始化 Android `userdata`；
5. 最后写回 `recovery.img` (`mmcblk0p24`) 与 `boot.img` (`mmcblk0p20`)，首次启动 Android 约需 2–5 分钟完成优化。
