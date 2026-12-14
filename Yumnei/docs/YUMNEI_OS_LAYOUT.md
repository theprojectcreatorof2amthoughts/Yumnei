# Yumnei V2.1 operating-system layout

Yumnei is an independently bootable operating system project. Its kernel owns
CPU privilege, memory, interrupts, scheduling, processes, syscalls, devices,
and the VFS. The root filesystem and userland are separate deliverables built
against those kernel interfaces. SetOS is a separate graphical platform above
Yumnei; it is not required to boot or use the base system.

## Filesystem namespace

| Path | Purpose |
| --- | --- |
| `/boot` | kernel image, bootloader configuration, initramfs |
| `/exf` | primary system executable directory (the Yumnei equivalent of `/bin`) |
| `/ess` | userland tree (the Yumnei equivalent of `/usr`) |
| `/ess/bin` | optional secondary user commands |
| `/ess/lib` | shared libraries and runtime components |
| `/ess/include` | development headers |
| `/ess/share` | architecture-independent data, documentation and locale data |
| `/etc` | system configuration |
| `/dev` | device nodes / device filesystem |
| `/proc` | process and kernel information filesystem |
| `/sys` | device and kernel object filesystem |
| `/var` | logs, package database, cache and mutable system state |
| `/tmp` | temporary files |
| `/home/<user>` | user home directories |

The names `exf` and `ess` are intentional Yumnei namespace choices. They
are not symlinks to `bin` and `usr`. The initial rootfs builder creates the
directory structure; mounting real dev/proc/sys filesystems and providing
persistent storage are kernel/VFS integration milestones.

## Home token

The Yumnei shell will reserve the exact token `-|` as the current user's home
directory expansion. It is a shell token, not a directory and not a kernel
pathname alias. Examples:

- `cd -|` changes to the current user's home.
- `ls -|/Documents` resolves to the Documents directory under that home.
- Quoting it (`'-|'`) keeps it literal.

Expansion must happen only as a complete unquoted token or as the leading
pathname component. It must not rewrite occurrences inside ordinary filenames.

## Command and privilege conventions

- `raex` is Yumnei's privileged-command frontend (the role commonly served
  by sudo). It requests an authenticated privilege transition from the OS;
  it is not an alias for a host's sudo command.
- `ypt` is Yumnei's package manager.
- `ins` is the package installation verb.

Examples of the intended target-system interface:

```sh
raex ypt ins editor
raex ypt remove editor
ypt search editor
ypt list
ypt info editor
```

The package manager must run without privilege for read-only queries. Package
installation/removal requires the package-management capability supplied by
the kernel's credential/security model. Do not implement this as a setuid
script or silently run host sudo.

## YPKG v1 package contract

A `.ypkg` archive is a gzip-compressed tar archive containing
`YUMNEI-PACKAGE.json` and a `payload/` tree. The manifest records format
version, package name/version, target architecture, dependencies, and each
installed relative path with a SHA-256 digest.

Package paths are rooted at the Yumnei filesystem root. For example,
`exf/hello` installs to `/exf/hello`; `ess/share/doc/hello/README`
installs to `/ess/share/doc/hello/README`. Absolute paths, parent traversal,
links, device nodes, duplicate paths, unknown archive entries, and checksum
mismatches are rejected.

The bootstrap `tools/ypt.py` supports package creation, verification,
metadata inspection, installation into an explicitly selected staging root,
removal, and listing. It is a host-side image-building tool, not yet the
native Yumnei `/exf/ypt` executable. It deliberately requires `--root` for
mutating commands so it cannot accidentally install into the developer's host
filesystem. Dependency resolution and signed repository indexes are future
work; the package metadata already carries dependency names.

## Build a root filesystem

```sh
python3 Yumnei/tools/mkrootfs.py build/rootfs
python3 Yumnei/tools/ypt.py pack packages/hello -o hello.ypkg
python3 Yumnei/tools/ypt.py verify hello.ypkg
python3 Yumnei/tools/ypt.py ins hello.ypkg --root build/rootfs
python3 Yumnei/tools/ypt.py list --root build/rootfs
```

This creates a real root filesystem staging tree and package database. It does
not claim to boot to a login prompt yet: that requires the x86-64 kernel's
VFS, init process, terminal/TTY, credential model, process loader and syscall
ABI to be implemented. Those are kernel milestones, not things a package
script can fake.

## Boot-to-shell acceptance path

The intended startup sequence is firmware/GRUB -> Yumnei kernel -> VFS/root
mount -> `/exf/init` -> device and pseudo-filesystem mounts -> login/session
manager -> Yumnei shell. The shell prints:

```text
Yumnei V2.1
Distributed by YNU Systems

root$user:
```

A release must not advertise this sequence as working until QEMU boots the
kernel, mounts the generated rootfs, starts init as PID 1, and accepts commands
through a kernel-provided TTY.
