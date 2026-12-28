# Coolpad B770 Proprietary Firmware Extraction Guide

Qualcomm / Coolpad proprietary firmware binaries are **NOT redistributed** in this Git repository. You must extract them cleanly from your own Coolpad B770 stock partitions before or during Linux installation.

> [!CAUTION]
> **NEVER** copy or share `modemst1`, `modemst2`, `fsg`, `fsc`, or `persist` outside your private local backup. Those partitions hold your unique device IMEI, calibration NV, and MAC data and are **NOT needed** by mainline Wi-Fi/BT or Venus.

## 1. Required Blobs & Target Paths

| Subsystem | Files Needed | Stock Source | Debian Target Path |
| :--- | :--- | :--- | :--- |
| **Wi-Fi / Bluetooth (`WCN3620`)** | `wcnss.mdt`, `wcnss.b00`, `wcnss.b01`, `wcnss.b02`, `wcnss.b04`, `wcnss.b06`, `wcnss.b09`, `wcnss.b10`, `wcnss.b11` | `modem` partition (`mmcblk0p1`) -> `/firmware/image/` | `/lib/firmware/qcom/msm8916/` (+ symlinks under `/lib/firmware/`) |
| **Video VPU (`Venus 1.8`)** | `venus.mdt`, `venus.mbn`, `venus.b00`–`venus.b04` | `system` partition (`mmcblk0p31`) -> `/vendor/firmware/` | `/lib/firmware/qcom/venus-1.8/` |
| **Baseband / GNSS (`MPSS`, optional/research)** | `mba.mbn`, `modem.mdt`, `modem.b00`–`modem.b26` | `modem` partition (`mmcblk0p1`) -> `/firmware/image/` | `/lib/firmware/qcom/msm8916/` |

## 2. How to Extract

1. While booted in rooted stock Android (or after pulling `modem` / mounting your backed-up `system.img`):
   ```bash
   # Example on PC using backed-up stock images:
   mkdir -p tmp_modem tmp_sys
   sudo mount -o ro,loop modem.img tmp_modem
   sudo mount -o ro,loop system.img tmp_sys

   ./scripts/extract-firmware.sh \
     --modem-dir tmp_modem/image \
     --vendor-fw-dir tmp_sys/vendor/firmware
   ```
2. Verify extracted blobs match the tested Coolpad B770 stock ROM checksums:
   ```bash
   (cd out/firmware/lib/firmware && sha256sum -c ../../../../firmware/SHA256SUMS.txt --ignore-missing)
   ```

> Note: `wcnss` + `venus-1.8` blobs suffice for all currently working mainline features (Wi-Fi, Bluetooth, HW H.264/VP8 decode/encode). `mba.mbn` + `modem.*` are only required if experimenting with Step 2 (cellular SIM) or Step 3 (GNSS over MPSS).
