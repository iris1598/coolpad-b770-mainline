# 已知问题与硬件限制说明 (`KNOWN_ISSUES.md`)

以下均为真机深入抓包、源码排查与硬件核验后的实锤边界条件：

## 1. 插卡蜂窝网络 / 通话 (`mpss` 默认禁用)
- **已验证正常的部分**：部署原厂 `mba.mbn` + `modem.*` 并启用 DTS `&mpss` 后，`4080000.remoteproc` 可正常拉起射频、识别 `Commercial_Volte-CSFB-DSDS-CMCC` 配置并搜索 `LTE Band 39`；`qmicli --uim-get-configuration` 确认基带 UIM 未开启锁卡（`Personalization features: all disabled`）。
- **已定位的阻塞根因**：
  1. 实测卡槽 1 在位检测脚（`gpio60`）未可靠报 `present`，卡槽 2 读取正常，但在激活 `Primary GW` 会话时，部分中国移动新版 5G/USIM 批次卡（如 `CMCCWD7USIM2.0A`）允许读取 `EF_IMSI`/`EF_UST`/`EF_START_HFN` 等 15 个核心文件（`SW=9000`），却拒绝 3G 遗留文件 `EF_THRESHOLD (6F5C)` 并返回 `SW=6982`，导致 2016 年版老基带固件 `MPSS.DPM.2.0.2` 触发 `QMI_UIM IND 0x0043`（`MMGSDI_ACCESS_DENIED`）并中止 USIM 激活。
  2. 此外 B770 为中国移动定制机，基带能力仅暴露 `gsm, lte, tds`（无 WCDMA / CDMA2000，不支持主线 VoLTE 语音）。
- **当前处理**：默认在 DTS 关闭 `&mpss` / `&mpss_mem` 并停用 `ModemManager`、`rmtfs` 等服务，节省约 **`87 MiB`** 可用内存（总物理可用从 `1880 MiB` 升至 `1967 MiB`）且零基带报错耗电。后续若有非 5G 批次中国移动 USIM 卡可直接在 DTS 开启 `&mpss` 复测。

## 2. GPS / GNSS 定位
- 结合原厂 DTS 与 `modem.b17` / `modem.b25` 确认，本机无独立外置 GPS UART 芯片，GNSS 完全耦合在高通 **WTR4905 + Hexagon `mpss`** 中，且无需 SIM 卡即可通过 `QMI LOC` 以 `standalone` 纯星历冷启拉流。
- 因关闭 `mpss` 无法单独跑 GPS，当前未默认开启。如需调试 GNSS，需恢复 `&mpss`、`&mpss_mem`、`&memshare`、`&gps_mem`（`~87 MiB` 内存开销）并安装 `geoclue-2.0`/`gpsd`/`gnss-share`，同时重新验证深度睡眠唤醒功耗。

## 3. Adreno 306 GPU 与 GTK4 渲染 (`GSK_RENDERER=cairo`)
- **已验证正常的部分**：
  - Wayland 合成器 `phoc` 一直通过 `/dev/dri/renderD128`（Freedreno `FD307`，Mesa `25.0.7`）正常使用 Adreno 306 硬件加速。
  - 独立 Wayland + OpenGL ES 2.0/3.0 应用在亮屏状态下（`bl_power=0, dpms=On`）可直接跑满硬件 60 FPS；实测 `es2gears_wayland` 在默认模式、`FD_MESA_DEBUG=sync`、`notile`、`nomsaa` 下均为 **`~60 FPS`** 且 **`0` 个 IOMMU fault**。
- **真实限制边界**：
  1. GTK4（`4.18.6`）在 `GSK_RENDERER=gl` 或 `ngl` 下会触发 MSM DRM/Adreno 306 硬件锁死（`msm_mdp ... hangcheck detected gpu lockup rb 0!`），因此仍通过 `/etc/environment` 全局固定 **`GSK_RENDERER=cairo`** 与 **`WEBKIT_DISABLE_DMABUF_RENDERER=1`**（WebKitGTK `2.54.5`），同时保持 WebKitGTK GPU 合成模式启用并通过 `GST_PLUGIN_FEATURE_RANK` 禁用浏览器 HEVC/AV1/VP9 软解，确保界面零锁死且在线 H.264/VP8 视频走 Venus 硬件解码。
  2. 锁屏/熄屏状态切换期间向 `FD307` 提交客户端 GLES 渲染可能触发 `qcom-iommu-ctx 1f09000.iommu-ctx: Unhandled context fault`（`fsr=0x40000202`）。自研 Wayland + EGL/GLES2 应用应严格跟随 `wl_surface.frame` 回调，并在灭屏/锁屏时停止提交 GPU 绘制命令。

## 4. USB OTG Host 供电与电池充电控制限制
- 主板采用 PM8916 内置线性充电器（`pm8916_lbc`），**不具备内部 5V VBUS 升压输出电路**。
- `gpio110` OTG ID 检测与 USB 双角色切换已正常工作（接 PC 自动 `device` 模式保持 `192.168.42.2` USB NCM SSH），但接入 U 盘等 USB 外设时必须使用**带外部 5V 供电的 OTG Hub 或 OTG Y 型供电线**。
- **充电软件控制边界（内核 `drivers/power/supply/pm8916_lbc.c` 实测）**：
  - 当前唯一可写的充电参数是 `/sys/class/power_supply/pm8916-lbc-chgr/constant_charge_current`（范围 `90 mA`–`1440 mA`，步进 `90 mA`，当前 `900000` μA）。
  - `pm8916_lbc_charger_configure()` 每次写入后都会强制置位 `CHG_EN | PSTG_EN`（寄存器 `0x49`），**当前主线驱动未暴露软件停充/禁用充电接口**；如需 80% 停充等电池保护策略需给 `pm8916_lbc.c` 打补丁。
  - 实测插 USB 充满时 `pm8916-bms-vm` 会上报 `voltage_now=4382600`（`4.3826V`，高于 `voltage_max_design=4350000`）、`health=Over voltage`、`status=Charging`。

## 5. 后置相机对焦与 PipeWire 分辨率上限
- **对焦马达 (`dw9718s` / `dw9719`, `/dev/v4l-subdev10`)**：
  - `libcamera` 0.8.0 `SoftISP` 当前不自动执行 VCM 连续自动对焦，内核驱动新增参数 `default_focus=256`（有效范围 `0..1023`）。
  - 为避免 PipeWire/WirePlumber 常驻持有 `/dev/v4l-subdev10` 导致 `pm8916_l10` (`2.8V`) 和 VCM 线圈持续通电，已通过补丁 `0011-media-i2c-dw9719-avoid-holding-runtime-pm-on-open.patch` 移除 `.open()`/`.close()` 的常驻 runtime PM 引用：空闲时 `3-000c` 保持 `suspended`（`usage=0`、`l10` `use=0`），仅在设置 `focus_absolute` 时上电并在空闲 `1000 ms` 后自动断电。
  - 若需要手动调焦测试，可运行：
    ```bash
    v4l2-ctl -d /dev/v4l-subdev10 -c focus_absolute=<0..1023>
    ```
    调到清晰数值后写入 `/etc/modprobe.d/b770-camera.conf` 持久化。
- **PipeWire 取景上限**：为避开 4x A53 软 ISP 在 `1920x1080` 下回退到 `3264x2448` (`7.5 fps`) 拖垮 Cairo UI，`libspa-libcamera.so` 主动将 PipeWire 枚举上限钳位在 `1280x960`（实际协商 `1280x720`）并做 `62 ms`（约 16 fps）节流。需要 `3256x2448` 全分辨率或后摄 `30 fps`（`1624x1224`）时可直接使用 `cam` / `v4l2-ctl`（绕过 PipeWire）。

## 6. 深度睡眠 (`s2idle`) 与待机功耗边界
- **SoC 未进入 XO Shutdown / VDDmin**：
  - `/sys/power/mem_sleep` 仅支持 `[s2idle]`（`SuspendState=freeze`）。
  - 虽然 `msm8916.dtsi` 默认启用了 `psci`，但运行时 `/proc/device-tree/psci/status` 为 `disabled`（由 `lk2nd` 按硬件/TZ 兼容性动态关闭），当前内核走 `qcom-spm-cpuidle`，每个 CPU 仅有 `WFI` 与单核 `cpu-sleep-0`，`cluster-retention` / `cluster-gdhs` 未启用。
  - `/sys/kernel/debug/qcom_stats/xosd` 与 `vmin` 长期为 `Count: 0`（`xosd Client Votes: 0x1010101`），表明 `s2idle` 期间 SoC 尚未进入真正的 XO Shutdown / VDDmin。虽然已开启 `CONFIG_QCOM_RPM_MASTER_STATS=y`，但当前 DT 下未生成对应 debugfs 节点。
- **已修复的外围功耗问题**：
  - `b770-perf-tune.sh` 解除 CPU `400 MHz` 与 GPU `400 MHz` 最低频锁死（恢复 `200 MHz` / `19.2 MHz`，`rate_limit_us=2000`）。
  - `dw9719` 补丁 `0011` 修复 PipeWire/WirePlumber 导致的 `pm8916_l10` (`2.8V`) 常驻上电。
  - `b770-auto-brightness` 改为自适应轮询（关闭自动亮度时零轮询阻塞，灭屏 `3.0s` 不读传感器，亮屏稳态 `1.5s`，步进调节 `0.35s`）。
  - 蓝牙默认 `AutoEnable=false`（开机保持 `Powered: no`，可在设置中按需开启）。

## 7. 首次刷机用户安全提醒
- 本仓库构建脚本生成的默认普通用户/root 示例密码均为 `admin`，部署后请务必尽快修改密码，避免未修改默认凭证时将 USB NCM/Wi-Fi 暴露于不受信任网络。
