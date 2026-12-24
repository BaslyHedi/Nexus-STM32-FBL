# SPDX-License-Identifier: Apache-2.0
# SPDX-FileCopyrightText: 2026 Hedi Basly
#
# File:      tools/tests/test_stamp_image.py
# Brief:     Tests of the image tool: python3 -m unittest discover -s tools/tests
# Element:   Nexus-Physical-01-04 (bootloader)
# Decisions: SW-17

import struct
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import stamp_image as tool


def image(size=0x503, stack=0x20001000, reset=0x08040481, record=b'APP_Nexus_v1_01-02-03\0'):
    data = bytearray(index % 251 for index in range(size))
    struct.pack_into('<II', data, 0, stack, reset)
    data[0x400:0x440] = record.ljust(0x40, b'\xff')
    return bytes(data)


class Stamp(unittest.TestCase):
    def test_a_stamped_image_passes_the_check(self):
        stamped = tool.stamp(image())
        tool.check(stamped)
        self.assertEqual(len(stamped) % 16, 0)
        self.assertEqual(struct.unpack_from('<I', stamped, 0x418)[0], len(stamped))
        self.assertEqual(tool.version(stamped), 'APP_Nexus_v1_01-02-03')

    def test_only_the_two_fields_and_the_padding_change(self):
        before, after = image(), tool.stamp(image())
        self.assertEqual(after[:0x418] + after[0x420:len(before)], before[:0x418] + before[0x420:])
        self.assertEqual(after[len(before):], b'\xff' * (len(after) - len(before)))

    def test_one_changed_bit_is_found(self):
        for offset in (0x10, 0x405, 0x418, 0x41C, 0x4FF):
            data = bytearray(tool.stamp(image()))
            data[offset] ^= 1
            with self.assertRaises(tool.ImageError, msg=hex(offset)):
                tool.check(bytes(data))

    def test_bad_images_are_refused(self):
        bad = {
            'no record': image(record=b''),
            'linked for the FBL region': image(reset=0x08000481),
            'even reset handler': image(reset=0x08040480),
            'stack outside the SRAM': image(stack=0x10001000),
            'too large': image(size=0x40001),
            'too short': image()[:0x420],
            'already stamped': tool.stamp(image()),
        }
        for name, data in bad.items():
            with self.assertRaises(tool.ImageError, msg=name):
                tool.stamp(data)


if __name__ == '__main__':
    unittest.main()
