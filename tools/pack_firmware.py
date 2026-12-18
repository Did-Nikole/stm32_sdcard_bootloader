#!/usr/bin/env python3
"""
@file pack_firmware.py
@brief Package an STM32 application binary into a lowercase firmware.upd image
       with the 12-byte UpdateTrailer_t (chip_id, packed version, STM32 CRC32).

Copyright (c) 2026 OpenApptNZ.com (Author: Nikole, Co-Author: Gemini)
Licensed under the MIT License (Attribution Required).
"""

import argparse
import struct
import sys

from mcu_db import get_mcu


def stm32_crc32(data: bytes) -> int:
    """Compute exact STM32 hardware CRC32 (poly 0x04C11DB7, 32-bit LE words, 0xFF pad)."""
    crc = 0xFFFFFFFF
    pad_len = (4 - (len(data) % 4)) % 4
    padded = data + (b"\xFF" * pad_len)
    for i in range(0, len(padded), 4):
        word = struct.unpack("<I", padded[i:i + 4])[0]
        crc ^= word
        for _ in range(32):
            if crc & 0x80000000:
                crc = ((crc << 1) ^ 0x04C11DB7) & 0xFFFFFFFF
            else:
                crc = (crc << 1) & 0xFFFFFFFF
    return crc


def pack_firmware(bin_path: str, out_path: str, version_str: str, chip_id: int) -> None:
    """Append 12-byte UpdateTrailer_t to bin_path and write out_path."""
    parts = version_str.split(".")
    if len(parts) != 3:
        raise ValueError("Version must be Major.Minor.Patch (e.g. 1.0.0)")
    major, minor, patch = int(parts[0]), int(parts[1]), int(parts[2])
    if not (0 <= major <= 255 and 0 <= minor <= 255 and 0 <= patch <= 255):
        raise ValueError("Version components must be 0..255")
    version_encoded = (major << 16) | (minor << 8) | patch

    with open(bin_path, "rb") as f:
        payload = f.read()

    crc_val = stm32_crc32(payload)
    trailer = struct.pack("<III", chip_id, version_encoded, crc_val)

    with open(out_path, "wb") as f:
        f.write(payload)
        f.write(trailer)

    print(f"[PACK] Chip ID:        0x{chip_id:08X}")
    print(f"[PACK] Ingested:       {len(payload)} bytes")
    print(f"[PACK] Target Version: {major}.{minor}.{patch} (0x{version_encoded:08X})")
    print(f"[PACK] STM32 CRC32:    0x{crc_val:08X}")
    print(f"[PACK] Output:         {out_path} ({len(payload) + 12} bytes)")


def main() -> None:
    parser = argparse.ArgumentParser(
        description="Pack an STM32 application .bin into a firmware.upd image."
    )
    parser.add_argument("input_bin", help="Path to raw application .bin")
    parser.add_argument("output_upd", help="Path to output firmware.upd")
    parser.add_argument("version", help="Semantic version Major.Minor.Patch (e.g. 1.0.0)")
    group = parser.add_mutually_exclusive_group()
    group.add_argument("--mcu", help="Target MCU name from mcu_db.py (e.g. stm32f407zet6)")
    group.add_argument("--chip-id", help="Explicit hex chip_id (e.g. 0x00000413)")
    args = parser.parse_args()

    if args.mcu:
        chip_id = get_mcu(args.mcu).dev_id
    elif args.chip_id:
        chip_id = int(args.chip_id, 0)
    else:
        chip_id = 0x00000413

    pack_firmware(args.input_bin, args.output_upd, args.version, chip_id)


if __name__ == "__main__":
    try:
        main()
    except Exception as exc:
        print(f"[PACK ERROR] {exc}", file=sys.stderr)
        sys.exit(1)
