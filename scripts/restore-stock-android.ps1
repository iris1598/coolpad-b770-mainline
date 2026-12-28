# SPDX-License-Identifier: MIT
# Coolpad B770 Stock Android Partition Restore Helper (Windows PowerShell)
#
# IMPORTANT:
#   lk2nd's fastboot flash handler can stall on sparse images containing large
#   CHUNK_TYPE_FILL blocks (e.g. stock system.simg / cache.img). Small raw
#   partitions (boot, recovery, persist) flash cleanly over fastboot, whereas
#   system.img.gz / cache.img.gz are much safer to stream-write from our pure
#   RAM USB-NCM rescue initramfs (`initrd.img` / Stage 5 rescue boot image).
#
# Run from the directory containing your private `backups/` folder.

param(
    [Parameter(Mandatory = $true)]
    [string]$BackupDir
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path "$BackupDir\boot.img") -or -not (Test-Path "$BackupDir\recovery.img")) {
    Write-Error "BackupDir must contain your backed up stock boot.img and recovery.img."
}

if (Test-Path "$BackupDir\SHA256SUMS.txt") {
    Write-Host "Tip: Verify backup integrity first via sha256sum -c SHA256SUMS.txt" -ForegroundColor Cyan
}

Write-Host "Checking Fastboot device..."
$fb = fastboot devices
if (-not $fb) {
    Write-Error "No fastboot device detected. Boot into lk2nd Fastboot (Vol+ + Vol- or Vol- at logo) first."
}
Write-Host $fb

$confirm = Read-Host "This will ERASE Linux on userdata/cache/boot/recovery and restore stock Android. Type YES to continue"
if ($confirm -ne "YES") {
    Write-Host "Aborted."
    exit 1
}

if (Test-Path "$BackupDir\persist.img") {
    Write-Host "Flashing stock persist.img..."
    fastboot flash persist "$BackupDir\persist.img"
}

Write-Host "Next steps for large system/cache images:"
Write-Host "  1. Boot pure-RAM rescue image: fastboot boot release-assets\initrd-stage5-rescue.img (or lk2nd rescue + initrd with b770.rescue)"
Write-Host "  2. Over USB NCM (192.168.42.2), stream stock system.img.gz -> /dev/mmcblk0p31 and cache.img.gz -> /dev/mmcblk0p26"
Write-Host "  3. mkfs.ext4 /dev/mmcblk0p32 (clean Android userdata) and dd boot.img / recovery.img back."
$smallOnly = Read-Host "Or press Y to flash ONLY boot.img and recovery.img right now (if system/cache were already restored)"
if ($smallOnly -eq "Y" -or $smallOnly -eq "y") {
    fastboot flash recovery "$BackupDir\recovery.img"
    fastboot flash boot "$BackupDir\boot.img"
    fastboot reboot
}
