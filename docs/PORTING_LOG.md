# Coolpad B770 主线 Linux 移植开发日志

本文档整理自项目第一阶段底层引导恢复至第八步相机调优的完整技术记录，去除了所有个人设备识别信息与本地工作机路径。

---

## 第一阶段：底层逆向与安全备份
- 核实硬件安全启动未熔断（`androidboot.sbc_flag=0`），原厂 `aboot` 对 `boot`/`recovery` 不校验高通签名。
- 逆向原厂 `aboot` 发现酷派定制了 **52 字节魔改 QCDT v3 表项**（多出 `hardver` 与 `product="B770"` 字段），导致标准 `dtbTool` 产物被拒绝。
- 从原厂 ROM 反编译 `stock_b770.dts`，掌握全机 GPIO、Regulator、TPS65132、OTM9605A 初始化指令序列与 `cont_splash_mem@83000000`（`20 MiB`, `no-map`）内存保留位置。

## 第二阶段：`lk2nd` 二级引导移植
- 为 `msm8916-mainline/lk2nd` 编写 `msm8916-coolpad-b770.dts`，以 `lk2nd,match-cmdline = "*product=B770*"` 匹配设备，并映射 `otm9605a` 面板系列。
- 解决原厂 `aboot` 校验：分别构建正常启动版 `lk2nd-b770-boot.img`（挂载 `/boot` `extlinux.conf`）与强制 Fastboot 版 `lk2nd-b770-recovery.img`（`LK2ND_FORCE_FASTBOOT=1`），统一用 Coolpad 52 字节 QCDT 头打包。

## 第三阶段：主线内核搭建与 USB Gadget
- 拉取 `msm8916-mainline/linux`（`wip/msm8916/7.0`, `ea3a5c52f`）并新建 `msm8916-coolpad-b770.dts`。
- 保留 `cont_splash_mem@83000000` 与 `ramoops@9f000000`，恢复 4 核 `SMP`、eMMC (`sdhc_1`) 与 USB ConfigFS (`CDC-ACM` + `CDC-NCM 192.168.42.2`)。

## 第四阶段：原生显示、背光平滑与花屏根治
- 通过 `linux-mdss-dsi-panel-driver-generator` 生成 `panel-coolpad-otm9605a.c`，接通 `tps65132`（`0x3e`, `gpio97`）正负偏压与 `gpio25`/`gpio98` 复位/背光控制。
- **修复调亮度屏幕残影/错位/黑屏漂移（重点驱动 bug）**：
  - 在 `drivers/gpu/drm/msm/dsi/phy/dsi_phy_28nm.c` 实现严格与 `recalc_rate()` 对齐的 `dsi_pll_28nm_calc_vco()` 量化逻辑，避免 `clk_byte2_determine_rate()` 出现 `+1 Hz` 误差导致 `/1.5` 分频错乱。
  - 在 `drivers/gpu/drm/msm/dsi/dsi_host.c` 增加 `if (!msm_host->enabled)` 保护，防止重复修改运行中的链路时钟。

## 第五阶段：外设驱动完善与系统桌面上线 (Debian 13 + Phosh)
- **触摸屏与电容三键**：启用 Goodix GT9157 (`0x5d`, `gpio12`/`13`)；通过 `/etc/udev/hwdb.d/61-b770-touchkeys.hwdb` 映射底部三键为 `left=menu`、`center=leftmeta`（桌面）、`right=esc`（返回），并在 `90_b770.gschema.override` 配合 `toggle-application-view` 打开应用网格。
- **Wi-Fi / 蓝牙修复**：
  - 针对无法连接 Wi-Fi（密码正确仍失败）：定位为高通 `WCN3620` 原厂固件拒收 2.4 GHz 40 MHz 绑定能力，在 `drivers/net/wireless/ath/wcn36xx/main.c` 对 `RF_IRIS_WCN3620` 清除 `40MHz HT` 标志后稳定连接。
  - 针对蓝牙默认被当作音箱及 OBEX 传文件失败：新增 `51-b770-bluez-roles.conf` 限定 `bluez5.roles = [ a2dp_source bap_source hfp_ag hsp_ag ]` 并配置 `obexd` 用户单元。
- **音频与耳机按键卡死修复**：
  - 在 `sound/soc/codecs/msm8916-wcd-analog.c` 引入 `mbhc_lock` 互斥锁，并在未完成机械插孔稳定前忽略 `mbhc_btn_press_irq_handler`，彻底解决“音量卡死在最小/最大”问题。
  - 编写 `Qualcomm/coolpad-b770/HiFi.conf` UCM2 配置与 `b770-audio-init.sh`，修正扬声器左右声道混音输出。
- **重力旋转与自动亮度**：
  - 校准 `lis2dh12` (`0x08`) `mount-matrix` 解决上下与左右横屏全反问题。
  - 针对暗色盖板玻璃造成 `ltr559` 读数过低，加 `90-b770-ltr559.rules` 提升积分时间与 96x 增益，编写 `/usr/local/bin/b770-auto-brightness` 曲线控制器并用 `libgsd-power-no-als.so` (`LD_PRELOAD`) 屏蔽 `gsd-power` 内置 ALS 抢占。
- **MicroSD**：启用 `&sdhc_2`（`gpio38` CD），支持 exFAT TF 卡读写。

## 第六阶段：功能补齐专题（第 0 – 第 8 步）
- **第 0–1 步（固件/模块、手电筒、Venus V1 硬解）**：规范化 `/lib/modules/$(uname -r)` 与 `/lib/firmware/qcom/` 路径；启用 `sgm3780` (`gpio31`) 手电筒；修复 `venus/venc.c` HFI 1.x 不支持 `H264_TRANSFORM_8X8` 的问题，打通 H.264/VP8/MPEG4 硬件解码与 VP8/H.264 编码。
- **第 2–3 步（插卡与 GPS 调研）**：完整抓包并逆向证实中国移动定制版能力 (`gsm, lte, tds`) 及 `EF_THRESHOLD (6F5C)` `SW=6982` 激活拒絶根因，证实 GPS 与 `mpss` 强绑定；随后默认关闭 `mpss` 释放 `87 MiB` 内存以保证日常流畅续航。
- **第 4 步（深度睡眠 `s2idle` 与冷启电源键修复）**：开启 `CONFIG_SUSPEND=y`；修复 `qcom_smd.c` (`IRQF_NO_SUSPEND`)、`smd-rpm.c` (`reinit_completion`)、`mdp5_plane.c` (`hwpipe` 恢复同步)；移除阻塞 `phrog` `IdleMonitor` D-Bus 导出的 `gvfs-udisks2-volume-monitor` 限制并用 Polkit + GSettings 替代；多轮冷启唤醒实测零失败。
- **第 5 步（前后摄首次点亮）**：通过自编 CCI 探测模块 `b770_cam_probe` 实锤后置 `OV8856` + `DW9718S`、前置 `GC2355`；补齐 `gcc-msm8916.c` `19.2 MHz` MCLK；修正 `ov8856.c` RDI 步进对齐模式表（`3264x2448`/`1632x1224`）及状态覆盖 bug；新写主线 `gc2355.c`；修复 `camss.c`/`camss-vfe.c` 单 VFE `CSID1` 错判和 `vfe0` 溢出时钟计算；配置 `udmabuf`/`dma_heap` 与 `rotation=<90>` 修正倒像。
- **第 6 步（USB OTG + 浏览器防卡死 + Venus 硬编根治）**：启用 `gpio110` `extcon-usb-gpio` 恢复 USB 双角色；通过 `GST_PLUGIN_FEATURE_RANK` 禁软解 HEVC/AV1/VP9 + 恢复 WebKit GPU 合成 + `earlyoom` + 512 MiB ZRAM 解决网页视频卡死；定位并在 `venus/venc.c` / `helpers.c` / `venc_ctrls.c` 中对 HFI V1 禁用 `VIDIOC_CREATE_BUFS` 与补充流控，彻底根治 `MP4/filesink` 硬编内核 `vbuffer.c:1319` / `AhbVbifErrorIRQ` 崩溃。
- **第 7 步（图形开机画面与基础性能优化）**：启用内核 `FRAMEBUFFER_CONSOLE_DEFERRED_TAKEOVER` + `plymouth-theme-phosh` 隐藏开机黑底文字；禁用高占用冗余后台任务与 `enable-animations`，冷启总耗时从 `11.40s` 降至 **`8.08s`**。
- **第 8 步（相机方案 B：质量与帧率深度优化）**：修正 `gc2355.c` `MEDIA_BUS_FMT_SRGGB10_1X10` 消除红蓝互换，为 `dw9719.c` 补入 `default_focus=256`；交叉编译 `libcamera 0.8.0-4~bpo13+1+b770.1` 补丁包启用 4 线程 SoftISP 与 `ov8856`/`gc2355` AWB/CCM/Gamma/Contrast/Saturation 调校配置；重编兼容 `pipewire 1.4.2` 的 `libspa-libcamera.so` 消除数组控件崩溃并稳定 `gnome-snapshot` `1280x720` 拍照与取景（CLI 后摄 `1624x1224` 提升至 `30.02 fps`，前摄 `19.90 fps`）。
