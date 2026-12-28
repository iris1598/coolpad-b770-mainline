# Coolpad B770 Mainline Linux Port (`coolpad,b770`)

酷派 B770（Qualcomm Snapdragon 410 / **MSM8916**，2 GB RAM + 16 GB eMMC）的主线 Linux 移植与日常可用化开源仓库。

本项目基于 **Linux 7.0 (`msm8916-mainline`)**、**`lk2nd` 二级引导**、**Debian 13 (`trixie`, arm64)** 与 **Phosh (`phrog`/`greetd`)** 桌面环境构建，所有驱动补丁、设备树、用户态相机调校与系统配置均已在真机完整编译、刷写与冷重启验证通过。

---

## 硬件支持矩阵

| 子系统 | 硬件 / 驱动 | 状态 | 说明 |
| :--- | :--- | :--- | :--- |
| **SoC / 内存 / 存储** | MSM8916 (4x Cortex-A53), 2 GiB RAM, 16 GiB eMMC (`sdhc_1`) | ✅ 正常 | 主线 4 核正常拉起；`512 MiB` LZ4 ZRAM + EarlyOOM |
| **引导器 (`lk2nd`)** | `msm8916-mainline/lk2nd` + Coolpad 52B QCDT 封装 | ✅ 正常 | 支持标准 `fastboot`、双槽救援（Vol+/Vol-）与 `extlinux.conf` |
| **屏幕显示 & 背光** | OTM9605A 540×960 MIPI DSI (`panel-coolpad-otm9605a`) + `TPS65132` + GPIO 背光 | ✅ 正常 | 28nm DSI PLL 量化修复，无花屏/残影，亮度平滑可调 |
| **GPU 3D 加速** | Adreno 306 (`freedreno` / Mesa) | ⚠️ 部分可用 | OpenGL ES / kmscube / WebKit GPU 合成正常；GTK4 需用 `GSK_RENDERER=cairo` 避开 GPU lockup |
| **触屏 & 电容导航键** | Goodix GT9157 (`goodix,gt911`, `0x5d`) + 底部三键 | ✅ 正常 | `hwdb` 映射：左=Menu / 中=Home / 右=Back (`Esc`) |
| **自动亮度 & 重力旋转** | Lite-On LTR-559 (`0x23`) + ST LIS2DH12 (`0x08`) | ✅ 正常 | 透光率补偿 + `b770-auto-brightness` + 修复 8 方位旋转矩阵 |
| **Wi-Fi & 蓝牙** | Qualcomm WCNSS / WCN3620 (`wcn36xx` + `btqcomsmd`) | ✅ 正常 | 修复 `WCN3620` 2.4 GHz 40 MHz HT cap 拒连问题；蓝牙角色设为手机 (`a2dp_source` / `hfp_ag`)，OBEX 文件传输正常 |
| **音频与耳机按键** | PM8916 WCD Codec + UCM2 (`coolpad-b770`) | ✅ 正常 | 扬声器（L+R 混音）、耳机插拔、听筒、双麦正常；修复 MBHC 耳机按键互斥锁卡死音量键 bug |
| **MicroSD 卡槽** | `sdhc_2` (`gpio38` CD) | ✅ 正常 | 支持 exFAT / FAT32 / ext4 即插读写 |
| **手电筒 / 闪光灯** | `SGM3780` (`gpio31`, `white:torch`) | ✅ 正常 | Phosh 快捷开关可控，稳定常亮 |
| **视频硬解 / 硬编** | Qualcomm Venus 1.8 (`HFI v1`, `/dev/video0` & `video1`/`3`/`4`) | ✅ 正常 | 修复 HFI 1.x `H264_TRANSFORM_8X8`、禁用 `VIDIOC_CREATE_BUFS` 与 V1 流控，修复 MP4 硬编内核崩溃；浏览器强制优先 H.264/VP8 硬解 |
| **前后双摄 + SoftISP** | 后置 OV8856 + DW9718S VCM；前置 GC2355；`libcamera 0.8.0` 4 线程 SoftISP | ✅ 正常 | 修复 GC2355 RGGB 红蓝反转、CAMSS RDI 时钟溢出、PipeWire SPA 720p 协商与 `assert(!isArray_)`；后摄 `30 fps` (`1624x1224`) / 前摄 `19.9 fps` |
| **USB Gadget / OTG Host** | `usb0` CDC-NCM (`192.168.42.2`) + `ttyGS0` ACM；`usb_id` (`gpio110`) | ✅ 正常 | 接电脑保持免驱 USB 网卡与 SSH；OTG 外接需用带 5V 供电的 Hub / Y 线（无主板 5V 升压） |
| **深度睡眠 (S2R)** | `CONFIG_SUSPEND=y` (`s2idle` + RPM `IRQF_NO_SUSPEND` + MDP5 `resume`) | ✅ 正常 | 实体电源键亮息屏与唤醒稳定，`phrog` 锁屏 D-Bus 阻塞已修复，音量键不误唤醒 |
| **开机画面 & 性能** | Plymouth (`phosh`) + `FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER` | ✅ 正常 | 开机隐藏黑色控制台直接进锁屏界面；总启动约 `8.08s` |
| **蜂窝移动网络 / 通话** | Hexagon MPSS (`MPSS.DPM.2.0.2`) | ❌ 暂缓 | 射频与基带可正常启动，但老基带激活部分新卡 `EF_THRESHOLD (6F5C)` 遭卡端 `SW=6982` 拒绝；且为中国移动定制版（仅 `gsm/lte/tds`，无 VoLTE） |
| **GPS / GNSS** | 集成于 WTR4905 + MPSS (`QMI LOC`) | ⚠️ 可选未开启 | 本机无独立 GPS 芯片，需开启 `mpss` 才可用（常驻减少约 `87 MiB` RAM），当前默认关闭 `mpss` 以省电和保留 `1967 MiB` 内存 |
| **振动器 & 电池电量** | `pm8916_vib` / `pm8916_bms_vm` + `pm8916_lbc` | ✅ 正常 | 电量曲线按原厂 DTS 校准 |
| **NFC** | 硬件未焊装 | — | 本机主板无 NFC 模块，原厂候选硬件如 `AK8963`/`KTD2026` 实测亦未焊装 |

---

## 仓库目录说明

```text
coolpad-b770-mainline/
├── lk2nd/                  # lk2nd Coolpad B770 设备树与规则补丁
├── kernel/
│   ├── patches/            # 基于 msm8916-mainline/linux (7.0) 的 10 个分组补丁与全量汇总补丁
│   ├── arch/               # 主线设备树 msm8916-coolpad-b770.dts 完整源码
│   ├── drivers/            # 新增独立驱动 (panel-coolpad-otm9605a.c, gc2355.c)
│   └── config/             # 验证内核完整 .config、savedefconfig 与分阶段配置片段
├── userspace/
│   ├── camera/             # libcamera 0.8.0 补丁 + 调校 YAML + PipeWire 1.4.2 SPA 插件适配补丁
│   └── tools/              # libgsd_power_no_als.c (LD_PRELOAD 源码)、CCI 相机探测模块等
├── initramfs/              # 救援与引导两用 BusyBox initramfs 源码及 reboot_rec 工具
├── rootfs-overlay/         # Debian 13 (trixie) Phosh 完整真机定制配置层（已脱敏）
├── scripts/                # 可复现全流程构建脚本（lk2nd / 内核 / initrd / 相机 / Debian / 固件提取）
├── firmware/               # 闭源高通固件提取指南与非隐私校验清单（不含任何专有二进制）
├── reference/              # 原厂 DTS 与早期恢复参考源码（纯文本参考）
└── docs/                   # 硬件资料、编译指南、刷机救援指南、移植日志与已知问题
```

---

## 快速开始

1. **先备份原厂分区**（尤其 `boot`、`recovery`、`aboot`、`persist`、`modemst1/2`、`fsg`）并提取自己手机的专有固件，详见 [docs/FLASHING.md](docs/FLASHING.md) 与 [firmware/README.md](firmware/README.md)。
2. **直接使用 GitHub Releases 预编译包**，或按照 [docs/BUILD.md](docs/BUILD.md) 从源码复现编译全套组件：
   - Bootloader: `./scripts/build-lk2nd.sh`
   - Linux 内核 & 模块: `./scripts/build-kernel.sh`
   - Initramfs: `./scripts/build-initramfs.sh`
   - 相机用户态（`libcamera 0.8.0` + `libspa-libcamera.so`）: `./scripts/build-camera-userspace.sh`
   - Debian 13 Phosh 根文件系统: `sudo ./scripts/build-debian-rootfs.sh`
3. 深入了解硬件与移植细节请阅读：
   - [docs/HARDWARE.md](docs/HARDWARE.md) — 硬件拓扑、GPIO/Regulator 映射、Coolpad 52B QCDT 格式逆向解析
   - [docs/PORTING_LOG.md](docs/PORTING_LOG.md) — 全阶段移植调试全记录
   - [docs/KNOWN_ISSUES.md](docs/KNOWN_ISSUES.md) — 当前限制、原因分析与规避方法

---

## 开源协议

- `kernel/` 内 Linux 内核与设备树源码、补丁遵循 **`GPL-2.0-only`**（[LICENSES/GPL-2.0-only.txt](LICENSES/GPL-2.0-only.txt)）。
- `lk2nd/` 遵循上游 **`BSD-3-Clause`**；`userspace/camera/libcamera-0.8.0/` 遵循上游 **`LGPL-2.1-or-later`**；`userspace/camera/pipewire-1.4.2-spa/` 遵循上游 **`MIT`**。
- 本项目原创脚本、用户态工具、配置覆盖层与文档遵循 **`MIT`**（[LICENSES/MIT.txt](LICENSES/MIT.txt)）。
- 本仓库**不包含**任何高通/酷派闭源二进制固件及个人设备数据（详见 [LICENSE](LICENSE)）。
