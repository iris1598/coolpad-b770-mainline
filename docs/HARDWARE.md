# Coolpad B770 硬件架构与逆向实锤资料

## 1. 基础规格

| 项目 | 实锤参数 |
| :--- | :--- |
| **机型 / 代号** | Coolpad B770 (`product=B770`, `hardver=0 / 1 / 10 / 11`)，中国移动定制版 |
| **SoC** | Qualcomm Snapdragon 410 (MSM8916, 4x ARM Cortex-A53) |
| **RAM / 存储** | 2 GiB LPDDR3 (`0x80000000`) / 16 GiB eMMC (`7824900.sdhci`) + MicroSD (`7864900.sdhci`) |
| **PMIC** | PM8916（内置线性充电 `pm8916_lbc`，`pm8916_bms_vm` 电量计） |
| **无线基带/射频** | WCNSS (Pronto + WCN3620, `2.4 GHz` Wi-Fi + BT)；Hexagon MPSS + WTR4905（移动版仅暴露 `gsm, lte, tds`） |
| **显示面板** | 5.5" 540×960 (`0x21c x 0x3c0`), 60 Hz MIPI DSI 2-lane Video 模式 (`OTM9605A`, Lide 550) |
| **GPU** | Qualcomm Adreno 306 (FD307) |
| **Bootloader** | Secure Boot 未熔断 (`androidboot.sbc_flag=0`)，`aboot` 对 `boot`/`recovery` 不强制校验高通测试签名 |

---

## 2. 魔改 52 字节 QCDT v3 启动头格式

Coolpad B770 原厂 `aboot` **拒绝标准 40 字节 QCDT v3 `dt.img`**（否则直接退回 fastboot 报错 `ERROR: Getting device tree address failed`）。实测表项长度为 **52 字节**（13 个小端 32-bit 字）：

```text
Offset  Type        Field
0x00    uint32      qcom,msm-id platform (0xce / 0xf8 / 0xf9 / 0xfa)
0x04    uint32      variant_id (0x08 = MTP)
0x08    uint32..    soc_rev / pmic_rev[0..3] / subtype (6 words)
0x20    uint32      Coolpad hardver (0, 1, 10, 11)
0x24    char[8]     Coolpad product ("B770\0...")
0x2c    uint32      DTB offset (2048-aligned)
0x30    uint32      DTB size   (2048-aligned)
```

仓库中的 [`scripts/mkcoolpad_qcdt.py`](../scripts/mkcoolpad_qcdt.py) 可自动将任意合法小尺寸 MSM8916 DTB 封装为 52 字节 Coolpad QCDT 头（用于启动自带 DTB 的 `lk2nd`），或从你的原厂 `boot.img` 中直接无损提取原始 QCDT 段。

---

## 3. 总线、传感器与摄像头物理拓扑

### 3.1 I2C 总线实测扫描清单
- **`i2c-0` / `blsp_i2c2` (`78b6000.i2c`)**
  - `0x08`: `st,lis2dh12-accel` 加速度计（已校准 `mount-matrix = "0","-1","0", "1","0","0", "0","0","1"`）
  - `0x23`: `liteon,ltr559` 光线/距离传感器（中断脚 `gpio113`, `proximity-near-level = 75`）
  - 原厂 DTS 候选 `0x0c` (`ak8963`)、`0x0e` (`kionix`)、`0x18` (`bosch`)、`0x30` (`ktd-leds`) 经真机总线扫描均为 `--`（未焊装）
- **`i2c-1` / `blsp_i2c4` (`78b8000.i2c`)**
  - `0x3e`: `ti,tps65132` 屏幕正负偏压芯片（`outp` 使能脚 `gpio97`）
- **`i2c-2` / `blsp_i2c5` (`78b9000.i2c`)**
  - `0x5d`: `goodix,gt911` (GT9157) 触屏及底部三枚电容键（`irq = gpio13`, `reset = gpio12`）
- **`blsp_i2c6` (`nfc-nci@e`)**
  - 机主实机拆证确认**无 NFC 模块**，保持禁用。

### 3.2 相机 CCI 总线 (`1b0c000`, `gpio29`/`30`)
| 角色 | 芯片 | CCI 地址 | 芯片 ID | CSI 接口与时钟 | 控制 GPIO 与供电 |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **后置主摄** | `ovti,ov8856` | `0x10` | `0x885a` | `CSIPHY0` 2-lane `<0 2>`, clk `<1>`, `mclk0 (gpio26) = 19.2 MHz` | `reset = gpio34 (LOW)`, `AVDD = gpio119 (2.8V)`, `DVDD = gpio120 (1.2V)`, `DOVDD = pm8916_l6` |
| **后置对焦马达** | `dongwoon,dw9718s` (`dw9719`) | `0x0c` | — | 共用 `cci_i2c0` | `vdd = pm8916_l10 (2.8V)` |
| **前置副摄** | `galaxycore,gc2355` | `0x3c` | `0x2355` | `CSIPHY1` 1-lane `<0>`, clk `<1>`, `mclk1 (gpio27) = 23.88 MHz` | `pwdn = gpio33 (HIGH)`, `reset = gpio28 (LOW)`, 共用 AVDD/DVDD/IOVDD |
| **闪光灯 / 手电筒** | `sgm3780` | GPIO | — | — | `gpio31 (ACTIVE_HIGH)` |

---

## 4. 关键 GPIO 与按键汇总

| GPIO | 方向/特性 | 功能 |
| :--- | :--- | :--- |
| `gpio12` / `gpio13` | Output / IRQ Falling | GT9157 Reset / Touch IRQ |
| `gpio25` / `gpio98` | Output / Active Low / High | 屏幕 OTM9605A Reset / 屏幕背光使能 (`backlight-gpios`) |
| `gpio26` / `gpio27` | Alt (`cam_mclk0` / `cam_mclk1`) | 后摄 `19.2 MHz` / 前摄 `23.88 MHz` MCLK |
| `gpio28` / `gpio33` | Output | 前摄 Reset (`LOW`) / Standby (`HIGH`) |
| `gpio31` | Output (`ACTIVE_HIGH`) | `white:torch` 闪光灯控制 |
| `gpio34` / `gpio35` | Output | 后摄 Reset (`LOW`) / 后摄 Standby 脚 (`bias-pull-down`) |
| `gpio38` | Input (`ACTIVE_LOW`, Pull-Up) | MicroSD 卡槽热插拔检测 (CD) |
| `gpio97` | Output (`ACTIVE_HIGH`) | TPS65132 正负偏压使能 |
| `gpio107` | Input (`ACTIVE_LOW`, Pull-Up) | 音量加 (`KEY_VOLUMEUP`)；音量减接 PM8916 `RESIN` |
| `gpio110` | Input (`Pull-Up`) | USB OTG ID 检测 (`extcon-usb-gpio`) |
| `gpio113` | Input (`IRQ_TYPE_EDGE_FALLING`, Pull-Up) | LTR-559 光距传感器中断 |
| `gpio119` / `gpio120` | Output (`ACTIVE_HIGH`) | 相机 AVDD `2.8V` / DVDD `1.2V` 固定 LDO 使能 |

---

## 5. `reserved-memory` 与关键 eMMC 分区表

- **内存保留区（主线 DTS）**：
  - `cont-splash@83000000`: `0x83000000` 大小 `0x01400000` (20 MiB, `no-map`) — **必须保留，否则早期启动踩踏 Splash 显存导致花屏！**
  - `ramoops@9f000000`: `0x9f000000` 大小 `0x00100000` (1 MiB) — pstore 崩溃日志。
  - 若实验性重新开启基带 `mpss`：原厂 `modem_adsp_mem` 为 `0x86800000` 大小 `0x5500000` (85 MiB)，紧邻 `peripheral_mem` (`0x8bd00000`, 6 MiB)。

- **常用 eMMC 分区（Linux 布局）**：
  - `aboot` (`mmcblk0p2`), `sbl1` (`mmcblk0p4`), `modemst1/2`, `fsg`：底层引导与基带校准区，**严禁改写**。
  - `modem` (`mmcblk0p1`, 64 MiB)：高通闭源固件源分区。
  - `misc` (`mmcblk0p14`, 1 MiB)：BCB 控制块（initramfs 启动后自动清零防止死循环进 recovery）。
  - `boot` (`mmcblk0p20`, 40 MiB) / `recovery` (`mmcblk0p24`, 40 MiB)：放置 `lk2nd` 正常启动镜像与强制 Fastboot 救援镜像。
  - `cache` (`mmcblk0p26`, 256 MiB)：Linux `/boot` (`ext2`, 存放 `vmlinuz`、`initrd.img`、`.dtb`、`extlinux/extlinux.conf`)。
  - `userdata` (`mmcblk0p32`, ~11.2 GiB)：Linux `/` 根分区 (`ext4`)，首次启动由 `b770-resize-root.service` 自动扩容至全分区。
