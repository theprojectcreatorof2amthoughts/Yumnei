# x86-64 root filesystem and YEX runtime

The x86-64 target now has a real boot-time storage path rather than stopping
after Multiboot2 memory-map validation.

## Boot and root mount

1. GRUB loads the Multiboot2 x86-64 kernel from the ISO or disk.
2. The kernel validates the Multiboot2 handoff and memory map.
3. The primary-master ATA PIO driver identifies the attached disk.
4. The kernel reads the MBR and locates the first Linux-type (0x83) partition.
5. The ext2 driver mounts that partition as `/`.

The first filesystem driver supports ext2 with 1 KiB blocks, the FILETYPE
incompat feature, direct blocks, single-indirect blocks, and double-indirect
blocks. It rejects unsupported incompat features and malformed directory
records. The initial root mount is read-only. `/exf`, `/home/root`, and the
other directories come from the ext2 image produced by `mkrootfs.py`.

The ATA driver is primary-master PIO using LBA28. AHCI, NVMe, GPT discovery,
partition selection, ext4, journaling, and filesystem writes are not yet
implemented.

## Native shell

The x86-64 kernel has a serial-console shell with `ls`, `cd`, `pwd`,
`cat`, `cfl`, and `cmdchk`. It starts in `/home/root`.

- `cfl source /exf` copies a file from the mounted root into a bounded RAM
  overlay at `/exf`.
- `cmdchk name` resolves `/exf/name.yex` (or uses the supplied `.yex`
  suffix), validates the YEX v1 header, and enters the program at CPL3.
- `int 0x80` syscalls provide write and exit.

The overlay is volatile. The ext2 root is read-only until block allocation,
inode/directory updates, crash-safe metadata ordering, and persistence tests
are implemented.

## Build and run

```sh
make -f Makefile.x86_64-smoke check
make -f Makefile.x86_64-smoke test
make -f Makefile.x86_64-smoke run
```

To create a root disk containing a YEX demo:

```sh
make -f Makefile.x86_64-smoke run-demo
```

The demo target generates `/home/root/test.yex`, builds an ext2 disk image,
boots the x86-64 kernel in QEMU, and runs the same `ls`, `cfl`, and
`cmdchk` commands. The QEMU serial console is interactive.
