#!/usr/bin/env python3
"""Verify the MT6589 LK build artifacts without third-party tools."""
import os
import struct
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, sys.argv[1]) if len(sys.argv) > 1 else os.path.join(ROOT, 'artifacts')
BUILD = os.path.join(ROOT, 'build', 'build-asus')


def pick(name):
    path = os.path.join(ART, name)
    if not os.path.exists(path):
        path = os.path.join(BUILD, name)
    return path


LK_BIN = pick('lk.bin')
LOGO_BIN = pick('logo.bin')
ELF = pick('lk')


def check_image(path, expected_name):
    data = open(path, 'rb').read()
    magic, size = struct.unpack_from('<II', data, 0)
    name = data[8:40].split(b'\0')[0].decode('ascii', 'replace')
    payload = len(data) - 512
    ok = magic == 0x58881688 and size == payload and name == expected_name
    print('%-48s magic=0x%08x size=%d payload=%d name=%r %s' %
          (os.path.relpath(path, ROOT), magic, size, payload, name,
           'OK' if ok else 'BAD'))
    return ok


def check_elf(path):
    data = open(path, 'rb').read(52)
    ok = data[:4] == b'\x7fELF' and data[4] == 1 and data[5] == 1
    machine = struct.unpack_from('<H', data, 18)[0]
    entry = struct.unpack_from('<I', data, 24)[0]
    ok = ok and machine == 40 and entry == 0x81E00000
    print('%-48s ELF32 LE ARM entry=0x%08x %s' %
          (os.path.relpath(path, ROOT), entry, 'OK' if ok else 'BAD'))
    return ok


def main():
    ok = True
    ok &= check_elf(ELF)
    ok &= check_image(LK_BIN, 'LK')
    ok &= check_image(LOGO_BIN, 'LOGO')
    print('VERIFY_OK' if ok else 'VERIFY_FAILED')
    return 0 if ok else 1


if __name__ == '__main__':
    sys.exit(main())
