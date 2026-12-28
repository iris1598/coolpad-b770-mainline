#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
"""
Coolpad B770 52-byte custom QCDT v3 helper.

Stock Coolpad B770 aboot expects a non-standard 52-byte QCDT v3 table entry
instead of upstream dtbTool's 40-byte entry:
  words[0..7] : platform_id, variant_id, soc_rev, pmic[0..3], subtype (8 x uint32 LE)
  word[8]     : Coolpad hardver (0, 1, 10, 11)
  bytes[36:44]: product string ("B770\\0...")
  word[11]    : DTB offset in image
  word[12]    : DTB size (2048-aligned)

Because lk2nd bundles its own DTB (`lk.bin-dtb`), aboot only needs this QCDT
header + valid FDT structure to load lk2nd cleanly.
"""

import argparse
import os
import struct
import sys

PAGE_SIZE = 2048
PLATFORMS = (0xCE, 0xF8, 0xF9, 0xFA)  # MSM8916 / 8216 / 8116 / 8616 IDs seen in stock QCDT
HARDVERS = (0, 1, 10, 11)             # B770 hardver variants seen in stock QCDT


def align_up(val: int, align: int) -> int:
    return (val + align - 1) // align * align


def extract_dt_from_bootimg(bootimg_path: str, out_path: str) -> None:
    with open(bootimg_path, "rb") as f:
        hdr = f.read(64)
        magic, ksz, _, rsz, _, ssz, _, _, pgsz, dt_sz = struct.unpack("<8s9I", hdr[:44])
        if magic != b"ANDROID!":
            raise ValueError(f"{bootimg_path}: not an Android boot image (magic={magic!r})")
        if dt_sz == 0:
            raise ValueError(f"{bootimg_path}: image has dt_size == 0")
        dt_off = pgsz + align_up(ksz, pgsz) + align_up(rsz, pgsz) + align_up(ssz, pgsz)
        f.seek(dt_off)
        dt_data = f.read(dt_sz)
    with open(out_path, "wb") as f:
        f.write(dt_data)
    print(f"Extracted {len(dt_data)} bytes of stock QCDT from {bootimg_path} -> {out_path}")


def wrap_dtb_as_coolpad_qcdt(dtb_path: str, out_path: str, product: str = "B770") -> None:
    with open(dtb_path, "rb") as f:
        dtb = f.read()
    if dtb[:4] != b"\xd0\x0d\xfe\xed":
        raise ValueError(f"{dtb_path}: invalid FDT magic (expected 0xd00dfeed)")

    padded_size = align_up(len(dtb), PAGE_SIZE)
    dtb_padded = dtb.ljust(padded_size, b"\x00")
    prod_bytes = product.encode("ascii")[:7].ljust(8, b"\x00")

    entries = []
    # Match stock 16-entry layout (4 platforms x 4 hardver entries pointing to the DTB at 0x800)
    dtb_offset = PAGE_SIZE
    for plat in PLATFORMS:
        for hwver in HARDVERS:
            entry = struct.pack(
                "<9I8s2I",
                plat,   # qcom,msm-id platform
                0x8,    # qcom,board-id MTP (0x08)
                0, 0, 0, 0, 0, 0,
                hwver,  # Coolpad hardver
                prod_bytes,
                dtb_offset,
                padded_size,
            )
            assert len(entry) == 52
            entries.append(entry)

    header = struct.pack("<4s2I", b"QCDT", 3, len(entries)) + b"".join(entries)
    assert len(header) <= PAGE_SIZE
    header = header.ljust(PAGE_SIZE, b"\x00")

    with open(out_path, "wb") as f:
        f.write(header)
        f.write(dtb_padded)
    print(f"Generated Coolpad 52-byte QCDT image ({len(header) + len(dtb_padded)} bytes) -> {out_path}")


def inspect_qcdt(qcdt_path: str) -> None:
    with open(qcdt_path, "rb") as f:
        data = f.read()
    magic, ver, cnt = struct.unpack("<4s2I", data[:12])
    print(f"File: {qcdt_path} ({len(data)} bytes) magic={magic!r} version={ver} count={cnt}")
    for i in range(cnt):
        off = 12 + i * 52
        words = struct.unpack("<9I8s2I", data[off:off + 52])
        prod = words[9].split(b"\x00", 1)[0].decode("ascii", errors="replace")
        print(f"  [{i:2d}] plat=0x{words[0]:x} var=0x{words[1]:x} hardver={words[8]:2d} "
              f"product={prod!r} off=0x{words[10]:x} size=0x{words[11]:x}")


def main() -> int:
    ap = argparse.ArgumentParser(description="Coolpad B770 custom 52-byte QCDT v3 tool")
    sub = ap.add_subparsers(dest="cmd", required=True)

    p_ext = sub.add_parser("extract", help="Extract stock QCDT dt segment from stock boot.img/recovery.img")
    p_ext.add_argument("bootimg", help="Path to stock boot.img or recovery.img")
    p_ext.add_argument("output", help="Output stock_qcdt.img path")

    p_wrap = sub.add_parser("wrap", help="Wrap a standard DTB into Coolpad B770 52-byte QCDT v3 format")
    p_wrap.add_argument("dtb", help="Input .dtb file (for lk2nd wrapper, any valid small MSM8916 DTB works)")
    p_wrap.add_argument("output", help="Output qcdt.img path")
    p_wrap.add_argument("--product", default="B770", help="Coolpad product string (default: B770)")

    p_info = sub.add_parser("info", help="Inspect a Coolpad QCDT image")
    p_info.add_argument("qcdt", help="Path to QCDT image")

    args = ap.parse_args()
    if args.cmd == "extract":
        extract_dt_from_bootimg(args.bootimg, args.output)
    elif args.cmd == "wrap":
        wrap_dtb_as_coolpad_qcdt(args.dtb, args.output, args.product)
    elif args.cmd == "info":
        inspect_qcdt(args.qcdt)
    return 0


if __name__ == "__main__":
    sys.exit(main())
