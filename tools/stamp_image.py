#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      tools/stamp_image.py
# Brief:     Writes the length and the CRC into the version record of an application image.
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-08, SW-11, SW-17
#
# The FBL starts an image only when its record holds them (src/image/image.hpp). The offsets are
# read from the headers of interface/, so they are written once.
"""Stamp an application image for the bootloader, or check a stamped one.

    stamp_image.py app.bin -o app_stamped.bin
    stamp_image.py --check app_stamped.bin
"""

import argparse
import re
import struct
import sys
import zlib
from pathlib import Path

INCLUDE = Path(__file__).resolve().parent.parent / 'interface' / 'include' / 'nexus_fbl'
RECORD = re.compile(rb'(APP|FBL)_[A-Za-z0-9]{5}_[A-Za-z0-9]{2}_\d\d-\d\d-\d\d\0')


class ImageError(Exception):
    pass


def defines():
    values = {}
    for name in ('memory_map.h', 'image_record.h'):
        text = (INCLUDE / name).read_text(encoding='utf-8')
        for key, value in re.findall(r'^#define NEXUS_(\w+) (0x[0-9A-Fa-f]+|\d+)$', text, re.MULTILINE):
            values[key] = int(value, 0)
    return values


D = defines()
RECORD_AT = D['VERSION_OFFSET']
LENGTH_AT = RECORD_AT + D['RECORD_IMAGE_LENGTH_OFFSET']
CRC_AT = RECORD_AT + D['RECORD_IMAGE_CRC_OFFSET']


def version(image):
    match = RECORD.match(image, RECORD_AT)
    if not match:
        raise ImageError(f'no version record at offset {RECORD_AT:#x}')
    return match.group()[:-1].decode('ascii')


def crc(image):
    """The CRC-32 of zlib, with the length and the CRC fields counted as 0xFF."""
    return zlib.crc32(image[:LENGTH_AT] + b'\xff' * 8 + image[CRC_AT + 4:])


def check_layout(image):
    """What the FBL asks of an image besides its CRC."""
    if len(image) > D['APP_FLASH_LENGTH']:
        raise ImageError(f'{len(image)} bytes do not fit the application region')
    if len(image) < RECORD_AT + D['VERSION_SIZE']:
        raise ImageError('too short to hold a version record')
    stack, reset = struct.unpack_from('<II', image, 0)
    if not D['SRAM_ORIGIN'] < stack <= D['SRAM_ORIGIN'] + D['SRAM_ALL_LENGTH'] or stack % 8:
        raise ImageError(f'the initial stack pointer {stack:#010x} is not in the SRAM')
    if not reset & 1 or not D['APP_FLASH_ORIGIN'] < reset < D['APP_FLASH_ORIGIN'] + len(image):
        raise ImageError(f'the reset handler {reset:#010x} is not in the image: is it linked for the application region?')
    version(image)


def stamp(image):
    padding = -len(image) % D['FLASH_WRITE_LENGTH']
    image = image + b'\xff' * padding
    check_layout(image)
    if image[LENGTH_AT:CRC_AT + 4] != b'\xff' * 8:
        raise ImageError('the length and CRC fields are not erased: already stamped, or something is placed there')
    return image[:LENGTH_AT] + struct.pack('<II', len(image), crc(image)) + image[CRC_AT + 4:]


def check(image):
    check_layout(image)
    length, expected = struct.unpack_from('<II', image, LENGTH_AT)
    if length != len(image):
        raise ImageError(f'the record says {length} bytes, the file has {len(image)}')
    if crc(image) != expected:
        raise ImageError(f'the record says CRC {expected:#010x}, the image has {crc(image):#010x}')


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('image', type=Path, help='a raw binary linked for the application region')
    parser.add_argument('-o', '--output', type=Path, help='where the stamped image goes')
    parser.add_argument('--check', action='store_true', help='check a stamped image and write nothing')
    args = parser.parse_args()
    if args.check == bool(args.output):
        parser.error('give either --output or --check')
    try:
        image = args.image.read_bytes()
        if args.output:
            image = stamp(image)
        check(image)
    except (ImageError, OSError) as error:
        sys.exit(f'FAIL {args.image}: {error}')
    if args.output:
        args.output.write_bytes(image)
    print(f'ok: {version(image)}, {len(image)} bytes, CRC {crc(image):#010x}')


if __name__ == '__main__':
    main()
