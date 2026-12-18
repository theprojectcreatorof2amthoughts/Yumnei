# YEX v1 executable format

YEX is Yumnei's native executable format. It is not ELF and does not wrap an
ELF file. The first implementation targets x86-64 and uses an 80-byte
little-endian header followed by a flat native code image.

## Header

| Offset | Field | Type |
|---:|---|---|
| 0 | Magic `YEX1` | 4 bytes |
| 4 | Version (1) | u16 |
| 6 | Header size (80) | u16 |
| 8 | Architecture (1 = x86-64) | u16 |
| 10 | Flags (must be zero) | u16 |
| 12 | Exact file size | u64 |
| 20 | Code offset | u64 |
| 28 | Code size | u64 |
| 36 | Data offset | u64 |
| 44 | Data size | u64 |
| 52 | Entry offset relative to code | u64 |
| 60 | Zero-initialized BSS size | u32 |
| 64 | Requested user stack size | u32 |
| 68 | Reserved, all zero | 12 bytes |

All integer fields are little-endian. Code and data ranges must be inside the
file and must not overlap. Entry must be inside the code range. V1 currently
limits BSS to 16 MiB and stack to 64 KiB–8 MiB; the first x86-64 runtime maps
a 1 MiB image and 64 KiB stack.

## User ABI

YEX v1 starts at CPL3 with `argc=0` and `argv=NULL`. System calls use
`int 0x80`:

| RAX | Operation | Arguments | Return |
|---:|---|---|---|
| 0 | exit | RDI = status | returns to shell |
| 1 | write | RDI = fd (1 or 2), RSI = buffer, RDX = byte count | bytes written or -1 |

The first runtime validates user pointers against the mapped image and stack.
There is no filesystem, process-spawn, or input syscall yet. Programs must
terminate through syscall 0.

## Create a smoke-test executable

From `Yumnei/`:

```sh
python3 tools/mkhello_yex.py build/rootfs/home/root/test.yex
```

This emits a native x86-64 YEX program that writes a greeting and exits. It
is a fixture generator, not a compiler. A compiler targeting YEX must emit
the header above and the syscall ABI.

## The `yex` application

The x86-64 shell provides the `yex` command as the native YEX launcher:

```text
root$user: yex help
YEX - Yumnei Executable launcher
Usage:
  yex run <file>       execute a .yex program
  yex verify <file>    validate a .yex executable
  yex info <file>      show executable metadata
```

A file path may be absolute or relative to the current directory. The
`.yex` extension is added when it is omitted.

```text
root$user: yex verify /home/root/test.yex
YEX verified: /home/root/test.yex
root$user: yex info /home/root/test.yex
File: /home/root/test.yex
Format: YEX v1
Architecture: x86-64
...
root$user: yex run /home/root/test.yex
Starting /home/root/test.yex
Hello from Yumnei YEX!
yex: process exited with status 0
```

The older `./program` shell form remains available and delegates to
`yex run`. The launcher validates the YEX header before execution; the
runtime then enforces its current image and stack limits.

YEX v1 execution is currently x86-64 only. The i686 build does not yet have
the user-mode execution environment required to launch YEX programs.

The ext2 root is mounted read-only in this milestone. The current `cfl`
command places copied applications in a bounded RAM overlay mounted at
`/exf`, so those copies do not survive reboot. Persistent ext2 file creation
and atomic updates are not yet implemented.

## Host-side PE and ELF conversion

The repository also provides `tools/yex.py`, a host-side conversion and
inspection utility:

```sh
python3 tools/yex.py convert input.elf -o output.yex
python3 tools/yex.py convert input.exe -o output.yex
python3 tools/yex.py verify output.yex
python3 tools/yex.py info output.yex
```

This is a constrained image converter, not a Windows or Linux compatibility
layer. It accepts only x86-64 ELF64 `ET_EXEC` images with load segments based
at `0x40000000`, and x86-64 PE32+ images with that same preferred image base.
The input must be freestanding and have no dynamic loader, imports, base
relocations, TLS, or other unsupported runtime metadata. The entry code must
already use the YEX v1 ABI (`int 0x80`, with YEX syscall numbers and registers)
and must fit the current 1 MiB image and 64 KiB stack limits.

Ordinary Linux binaries using the Linux syscall ABI and ordinary Windows
programs using Win32 APIs are not compatible merely because their image can
be parsed. The converter rejects common dynamic/import-dependent formats
rather than emitting a misleading executable. It does not translate machine
instructions, calling conventions, system calls, or library APIs.

The converter currently runs on the development host; it is not yet an
in-OS command. The in-OS `yex` shell application continues to provide
`run`, `verify`, and `info` for installed YEX files.
