#!/usr/bin/env python3
"""Standalone reimplementation of MediaTek mediatek/build/tools/mkimage.

Format (verified by disassembly of the original i386 binary):
  0x00 u32 magic 0x58881688
  0x04 u32 payload size
  0x08 char name[32], NUL padded
  0x28..0x1FF filled with 0xFF
The 512-byte header is followed by the unmodified payload.
"""
import struct
import sys


def main():
    if len(sys.argv) != 3:
        sys.stderr.write('Usage: mkimage <image_file> <image_name>\n')
        return 1
    with open(sys.argv[1], 'rb') as f:
        data = f.read()
    name = sys.argv[2].encode('ascii', 'replace')[:32]
    hdr = bytearray(b'\xff' * 512)
    struct.pack_into('<I', hdr, 0, 0x58881688)
    struct.pack_into('<I', hdr, 4, len(data))
    hdr[8:8 + len(name)] = name
    # strncpy() in the original zero-fills the remainder of the 32-byte field
    hdr[8 + len(name):40] = b'\x00' * (32 - len(name))
    sys.stdout.buffer.write(hdr)
    sys.stdout.buffer.write(data)
    return 0


if __name__ == '__main__':
    sys.exit(main())
