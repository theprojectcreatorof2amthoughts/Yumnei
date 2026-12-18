import struct
import unittest
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from yex import HEADER, USER_BASE, YexError, build_yex, convert_elf64, convert_pe32plus, inspect


def make_elf():
    raw = bytearray(0x102)
    raw[:16] = b"\x7fELF" + bytes([2, 1, 1]) + bytes(9)
    struct.pack_into("<HHIQQQIHHHHHH", raw, 16,
                     2, 62, 1, USER_BASE, 64, 0, 0,
                     64, 56, 1, 64, 0, 0)
    struct.pack_into("<IIQQQQQQ", raw, 64,
                     1, 5, 0x100, USER_BASE, USER_BASE, 2, 2, 0x1000)
    raw[0x100:0x102] = b"\x90\xc3"
    return bytes(raw)


def make_pe(imports=False):
    raw = bytearray(0x400)
    raw[:2] = b"MZ"
    struct.pack_into("<I", raw, 0x3c, 0x80)
    raw[0x80:0x84] = b"PE\0\0"
    struct.pack_into("<HHIIIHH", raw, 0x84, 0x8664, 1, 0, 0, 0, 240, 0x22)
    opt = 0x98
    struct.pack_into("<H", raw, opt, 0x20b)
    struct.pack_into("<I", raw, opt + 16, 0x1000)
    struct.pack_into("<Q", raw, opt + 24, USER_BASE)
    struct.pack_into("<II", raw, opt + 56, 0x2000, 0x200)
    struct.pack_into("<I", raw, opt + 108, 16)
    if imports:
        struct.pack_into("<II", raw, opt + 112 + 8, 0x1100, 20)
    sec = opt + 240
    raw[sec:sec + 8] = b".text\0\0\0"
    struct.pack_into("<IIII", raw, sec + 8, 2, 0x1000, 0x200, 0x200)
    struct.pack_into("<I", raw, sec + 36, 0x60000020)
    raw[0x200:0x202] = b"\x90\xc3"
    return bytes(raw)


class YexConverterTests(unittest.TestCase):
    def test_build_yex_header(self):
        result = build_yex(b"\x90\xc3", 0)
        fields = HEADER.unpack_from(result)
        self.assertEqual(fields[0], b"YEX1")
        self.assertEqual(fields[5], len(result))
        self.assertEqual(fields[7], 2)

    def test_convert_elf64_static_image(self):
        image, entry = convert_elf64(make_elf())
        self.assertEqual(image, b"\x90\xc3")
        self.assertEqual(entry, 0)

    def test_convert_pe32plus_image(self):
        image, entry = convert_pe32plus(make_pe())
        self.assertEqual(len(image), 0x2000)
        self.assertEqual(image[0x1000:0x1002], b"\x90\xc3")
        self.assertEqual(entry, 0x1000)

    def test_reject_pe_imports(self):
        with self.assertRaisesRegex(YexError, "imports"):
            convert_pe32plus(make_pe(imports=True))

    def test_reject_non_yex_image_base_elf(self):
        raw = bytearray(make_elf())
        struct.pack_into("<Q", raw, 24, 0x40100000)
        with self.assertRaises(YexError):
            convert_elf64(bytes(raw))


if __name__ == "__main__":
    unittest.main()
