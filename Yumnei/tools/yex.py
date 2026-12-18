#!/usr/bin/env python3
"""Convert restricted freestanding PE32+ and ELF64 images to Yumnei YEX v1."""
from __future__ import annotations

import argparse
import hashlib
import struct
import sys
from pathlib import Path

USER_BASE = 0x40000000
MAX_IMAGE = 1024 * 1024
HEADER = struct.Struct("<4sHHHHQQQQQQII12s")
STACK_SIZE = 64 * 1024


class YexError(Exception):
    pass


def checked_range(offset: int, length: int, total: int, label: str) -> None:
    if offset < 0 or length < 0 or offset > total or length > total - offset:
        raise YexError(f"{label} lies outside the input file")


def build_yex(image: bytes, entry: int) -> bytes:
    if not image or len(image) > MAX_IMAGE:
        raise YexError(f"mapped image must be between 1 and {MAX_IMAGE} bytes")
    if entry < 0 or entry >= len(image):
        raise YexError("entry point is outside the mapped image")
    file_size = HEADER.size + len(image)
    header = HEADER.pack(
        b"YEX1", 1, HEADER.size, 1, 0, file_size,
        HEADER.size, len(image), file_size, 0, entry,
        0, STACK_SIZE, b"\0" * 12,
    )
    return header + image


def convert_elf64(raw: bytes) -> tuple[bytes, int]:
    if len(raw) < 64 or raw[:4] != b"\x7fELF":
        raise YexError("not an ELF file")
    ident = raw[:16]
    if ident[4] != 2 or ident[5] != 1 or ident[6] != 1:
        raise YexError("only little-endian ELF64 version 1 is supported")
    fields = struct.unpack_from("<HHIQQQIHHHHHH", raw, 16)
    etype, machine, version, entry, _phoff, shoff, _flags, ehsize, phentsize, phnum, shentsize, shnum, _shstr = fields
    if etype != 2 or machine != 62 or version != 1:
        raise YexError("ELF input must be a statically linked x86-64 ET_EXEC image")
    if ehsize != 64 or phentsize != 56 or not phnum:
        raise YexError("unsupported or missing ELF program-header table")
    checked_range(_phoff, phentsize * phnum, len(raw), "ELF program-header table")
    segments = []
    for i in range(phnum):
        p_type, p_flags, p_offset, p_vaddr, _paddr, p_filesz, p_memsz, _align = struct.unpack_from(
            "<IIQQQQQQ", raw, _phoff + i * phentsize
        )
        if p_type in (2, 3, 7):
            names = {2: "PT_DYNAMIC", 3: "PT_INTERP", 7: "PT_TLS"}
            raise YexError(f"ELF {names[p_type]} is unsupported")
        if p_type != 1:
            continue
        if p_memsz < p_filesz:
            raise YexError("ELF load segment has p_memsz smaller than p_filesz")
        checked_range(p_offset, p_filesz, len(raw), "ELF load segment")
        if p_memsz:
            segments.append((p_flags, p_vaddr, p_offset, p_filesz, p_memsz))
    if not segments:
        raise YexError("ELF contains no loadable segments")
    if min(s[1] for s in segments) != USER_BASE:
        raise YexError(f"ELF must be linked at YEX user base 0x{USER_BASE:x}")
    end = max(vaddr + memsz for _flags, vaddr, _off, _fs, memsz in segments)
    if end < USER_BASE or end - USER_BASE > MAX_IMAGE:
        raise YexError("ELF mapped image exceeds the YEX 1 MiB runtime limit")
    image = bytearray(end - USER_BASE)
    occupied = bytearray(len(image))
    entry_ok = False
    for flags, vaddr, offset, filesz, memsz in segments:
        start = vaddr - USER_BASE
        stop = start + memsz
        if start < 0 or stop > len(image):
            raise YexError("ELF load segment is outside the mapped image")
        for j in range(start, stop):
            if occupied[j]:
                raise YexError("overlapping ELF PT_LOAD memory ranges are unsupported")
            occupied[j] = 1
        image[start:start + filesz] = raw[offset:offset + filesz]
        if flags & 1 and vaddr <= entry < vaddr + memsz:
            entry_ok = True
    if not entry_ok:
        raise YexError("ELF entry point is not inside an executable PT_LOAD segment")
    return bytes(image), entry - USER_BASE


def convert_pe32plus(raw: bytes) -> tuple[bytes, int]:
    if len(raw) < 64 or raw[:2] != b"MZ":
        raise YexError("not a PE executable")
    peoff = struct.unpack_from("<I", raw, 0x3c)[0]
    checked_range(peoff, 24, len(raw), "PE header")
    if raw[peoff:peoff + 4] != b"PE\0\0":
        raise YexError("invalid PE signature")
    machine, section_count, _timestamp, _sym, _nsyms, opt_size, characteristics = struct.unpack_from(
        "<HHIIIHH", raw, peoff + 4
    )
    if machine != 0x8664 or not section_count or characteristics & 0x2000:
        raise YexError("only x86-64 PE32+ executable images (not DLLs) are supported")
    opt = peoff + 24
    checked_range(opt, opt_size, len(raw), "PE optional header")
    if opt_size < 112 or struct.unpack_from("<H", raw, opt)[0] != 0x20b:
        raise YexError("PE optional header is not PE32+")
    entry = struct.unpack_from("<I", raw, opt + 16)[0]
    image_base = struct.unpack_from("<Q", raw, opt + 24)[0]
    image_size, headers_size = struct.unpack_from("<II", raw, opt + 56)
    directory_count = struct.unpack_from("<I", raw, opt + 108)[0]
    if image_base != USER_BASE:
        raise YexError(f"PE must be linked at YEX image base 0x{USER_BASE:x}")
    if not image_size or image_size > MAX_IMAGE or not entry or entry >= image_size:
        raise YexError("PE image size or entry point exceeds YEX runtime limits")
    if headers_size > image_size:
        raise YexError("PE headers exceed SizeOfImage")
    directory_start = opt + 112
    checked_range(directory_start, min(directory_count, 16) * 8, opt + opt_size, "PE data directories")
    forbidden = {1: "imports", 3: "exception/unwind metadata", 5: "base relocations",
                 9: "TLS", 10: "load configuration", 13: "delay imports", 14: "CLR/.NET metadata"}
    for index, label in forbidden.items():
        if index < directory_count:
            rva, size = struct.unpack_from("<II", raw, directory_start + index * 8)
            if rva or size:
                raise YexError(f"PE {label} are unsupported")
    section_table = opt + opt_size
    checked_range(section_table, section_count * 40, len(raw), "PE section table")
    image = bytearray(image_size)
    occupied = bytearray(image_size)
    checked_range(0, headers_size, len(raw), "PE headers")
    image[:headers_size] = raw[:headers_size]
    occupied[:headers_size] = b"\1" * headers_size
    entry_executable = False
    for i in range(section_count):
        off = section_table + i * 40
        name = raw[off:off + 8].split(b"\0", 1)[0].decode("ascii", "replace")
        virtual_size, rva, raw_size, raw_offset = struct.unpack_from("<IIII", raw, off + 8)
        characteristics = struct.unpack_from("<I", raw, off + 36)[0]
        span = max(virtual_size, raw_size)
        if not span:
            continue
        if rva > image_size or span > image_size - rva:
            raise YexError(f"PE section {name!r} exceeds SizeOfImage")
        checked_range(raw_offset, raw_size, len(raw), f"PE section {name!r}")
        if any(occupied[rva:rva + span]):
            raise YexError(f"PE section {name!r} overlaps another mapped region")
        occupied[rva:rva + span] = b"\1" * span
        image[rva:rva + raw_size] = raw[raw_offset:raw_offset + raw_size]
        if characteristics & 0x20000000 and rva <= entry < rva + span:
            entry_executable = True
    if not entry_executable:
        raise YexError("PE entry point is not inside an executable section")
    return bytes(image), entry


def convert_file(source: Path, destination: Path, fmt: str = "auto") -> None:
    raw = source.read_bytes()
    detected = fmt
    if detected == "auto":
        if raw.startswith(b"\x7fELF"):
            detected = "elf"
        elif raw.startswith(b"MZ"):
            detected = "pe"
        else:
            raise YexError("unrecognized input; expected ELF64 or PE32+")
    if detected == "elf":
        image, entry = convert_elf64(raw)
    elif detected == "pe":
        image, entry = convert_pe32plus(raw)
    else:
        raise YexError("format must be auto, elf, or pe")
    output = build_yex(image, entry)
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(output)
    print(f"created {destination} ({len(output)} bytes; {detected.upper()} -> YEX v1)")


def inspect(path: Path, verify_only: bool = False) -> None:
    raw = path.read_bytes()
    if len(raw) < HEADER.size:
        raise YexError("truncated YEX header")
    fields = HEADER.unpack_from(raw)
    magic, version, hsize, arch, flags, file_size, code_off, code_size, data_off, data_size, entry, bss, stack, reserved = fields
    if (magic != b"YEX1" or version != 1 or hsize != HEADER.size or arch != 1 or flags or
        file_size != len(raw) or not code_size or entry >= code_size or
        code_off < hsize or code_off > len(raw) or code_size > len(raw) - code_off or
        data_off < code_off + code_size or data_off > len(raw) or data_size > len(raw) - data_off or
        bss > 16 * 1024 * 1024 or not 65536 <= stack <= 8 * 1024 * 1024 or any(reserved)):
        raise YexError("invalid or unsupported YEX v1 executable")
    if not verify_only:
        print(f"Format: YEX v{version}")
        print("Architecture: x86-64")
        print(f"File size: {file_size}")
        print(f"Code size: {code_size}")
        print(f"Data size: {data_size}")
        print(f"Entry offset: {entry}")
        print(f"BSS size: {bss}")
        print(f"Stack size: {stack}")
        print(f"SHA-256: {hashlib.sha256(raw).hexdigest()}")
    else:
        print(f"YEX verified: {path}")


def main() -> int:
    parser = argparse.ArgumentParser(prog="yex", description="Yumnei executable image tools")
    sub = parser.add_subparsers(dest="command", required=True)
    convert = sub.add_parser("convert", help="convert a restricted PE32+ or ELF64 image")
    convert.add_argument("input", type=Path)
    convert.add_argument("-o", "--output", required=True, type=Path)
    convert.add_argument("--format", choices=("auto", "pe", "elf"), default="auto")
    verify = sub.add_parser("verify", help="validate a YEX v1 executable")
    verify.add_argument("file", type=Path)
    info = sub.add_parser("info", help="show YEX v1 metadata")
    info.add_argument("file", type=Path)
    args = parser.parse_args()
    try:
        if args.command == "convert":
            convert_file(args.input, args.output, args.format)
        else:
            inspect(args.file, args.command == "verify")
    except (OSError, YexError, struct.error) as exc:
        print(f"yex: error: {exc}", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
