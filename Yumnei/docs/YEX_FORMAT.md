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

## Run from the shell

```text
root$user: ls
test.yex
root$user: cfl test.yex /exf
root$user: cmdchk test
/exf/test.yex
Hello from Yumnei YEX!
root$user:
```

The current `cfl` implementation places the copied executable in a bounded
RAM overlay mounted at `/exf`. The ext2 root itself is mounted read-only in
this milestone, so overlay copies do not survive reboot. Persistent ext2
file creation and atomic updates are not yet implemented.
