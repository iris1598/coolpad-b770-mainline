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
- **现象**：GTK4 应用（如 `gnome-snapshot` 相机）在 `GSK_RENDERER=gl` 或 `ngl` 下运行会触发 MSM DRM/Adreno 306 硬件锁死（`msm_mdp ... hangcheck detected gpu lockup rb 0!`）导致花屏或界面冻结。
- **方案**：通过 `/etc/environment` 全局固定 **`GSK_RENDERER=cairo`** 与 **`WEBKIT_DISABLE_DMABUF_RENDERER=1`**，同时保持 WebKitGTK GPU 合成模式启用（**不**设置 `WEBKIT_DISABLE_COMPOSITING_MODE=1`）并通过 `GST_PLUGIN_FEATURE_RANK` 禁用浏览器 HEVC/AV1/VP9 软解，确保界面零锁死且在线 H.264/VP8 视频走 Venus 硬件解码。

## 4. USB OTG Host 供电与外设限制
- 主板采用 PM8916 内置线性充电器（`pm8916_lbc`），**不具备内部 5V VBUS 升压输出电路**。
- `gpio110` OTG ID 检测与 USB 双角色切换已正常工作（接 PC 自动 `device` 模式保持 `192.168.42.2` USB NCM SSH），但接入 U 盘等 USB 外设时必须使用**带外部 5V 供电的 OTG Hub 或 OTG Y 型供电线**。

## 5. 后置相机对焦与 PipeWire 分辨率上限
- **对焦马达 (`dw9718s` / `dw9719`)**：`libcamera` 0.8.0 `SoftISP` 当前不自动执行 VCM 连续自动对焦，内核驱动新增参数 `default_focus=256`（有效范围 `0..1023`）。若实际远近场景焦距不合意，可运行：
  ```bash
  v4l2-ctl -d /dev/v4l-subdev10 -c focus_absolute=<0..1023>
  ```
  调到清晰数值后写入 `/etc/modprobe.d/b770-camera.conf` 持久化。
- **PipeWire 取景上限**：为避开 4x A53 软 ISP 在 `1920x1080` 下回退到 `3264x2448` (`7.5 fps`) 拖垮 Cairo UI，`libspa-libcamera.so` 主动将 PipeWire 枚举上限钳位在 `1280x960`（实际协商 `1280x720`）并做 `62 ms`（约 16 fps）节流。需要 `3256x2448` 全分辨率或后摄 `30 fps`（`1624x1224`）时可直接使用 `cam` / `v4l2-ctl`（绕过 PipeWire）。

## 6. 首次刷机用户安全提醒
- 本仓库构建脚本生成的默认普通用户/root 示例密码均为 `admin`，部署后请务必尽快修改密码，避免未修改默认凭证时将 USB NCM/Wi-Fi 暴露于不受信任网络。
