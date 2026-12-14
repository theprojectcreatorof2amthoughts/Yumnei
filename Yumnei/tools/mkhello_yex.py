#!/usr/bin/env python3
"""Generate a tiny native x86-64 YEX v1 executable for the Yumnei smoke test."""
from __future__ import annotations
import argparse
from pathlib import Path
import struct

USER_BASE = 0x40000000
HEADER_SIZE = 80

def build(message: bytes) -> bytes:
    # Linux-like register convention, but Yumnei's own int 0x80 syscall ABI:
    # rax=1 write(rdi=fd, rsi=buffer, rdx=length); rax=0 exit(rdi=status).
    code = bytearray()
    code += bytes.fromhex("48 c7 c0 01 00 00 00")       # mov rax, 1
    code += bytes.fromhex("48 c7 c7 01 00 00 00")       # mov rdi, 1
    code += bytes.fromhex("48 be") + b"\0" * 8         # movabs rsi, message address
    code += bytes.fromhex("48 c7 c2") + struct.pack("<I", len(message))
    code += bytes.fromhex("cd 80")                     # int 0x80
    code += bytes.fromhex("48 31 ff")                   # xor rdi, rdi
    code += bytes.fromhex("48 31 c0")                   # xor rax, rax
    code += bytes.fromhex("cd 80")                     # int 0x80
    message_offset = HEADER_SIZE + len(code)
    struct.pack_into("<Q", code, 16, USER_BASE + message_offset)
    code += message
    file_size = HEADER_SIZE + len(code)
    header = struct.pack(
        "<4sHHHHQQQQQQII12s",
        b"YEX1", 1, HEADER_SIZE, 1, 0,
        file_size, HEADER_SIZE, len(code), file_size, 0, 0,
        0, 65536, b"\0" * 12,
    )
    assert len(header) == HEADER_SIZE
    return header + code

def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path)
    parser.add_argument("--message", default="Hello from Yumnei YEX!\\n")
    args = parser.parse_args()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_bytes(build(args.message.encode("utf-8")))
    print(f"created {args.output} ({args.output.stat().st_size} bytes)")

if __name__ == "__main__":
    main()
