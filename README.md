# Yumnei

Yumnei is an independently bootable kernel project and the kernel foundation for SetOS, a separate graphical operating system.

**Current development milestone:** Yumnei V2.1 is bringing up the x86-64 kernel path. The current 32-bit kernel remains available as the legacy build while the x86-64 foundation is developed and tested independently. The x86-64 smoke image now validates the Multiboot2 handoff, enters long mode, prints the Yumnei system banner, and inspects the bootloader memory map.

The long-term architecture is native x86-64 with a deliberate 32-bit application compatibility path. The future application format is the custom, versioned `.yex` format shared by Y_, Y++, and Shay; YEX is not ELF. SetOS remains a separate graphical operating system built above Yumnei.

## Build and boot

From the `Yumnei` directory:

    make

This currently builds the existing legacy kernel as `krnl.elf`. To create a bootable GRUB2 ISO containing that kernel:

    make install-image

The generated `yumnei.iso` can boot Yumnei from a virtual CD or USB drive. The target stages the built kernel and GRUB configuration; it does not write to a physical drive.

To build a bootable raw hard-drive image:

    make disk-image

The generated image includes a GRUB BIOS bootloader, an ext2 system partition, and the current kernel. Test it in QEMU with:

    make run-disk-image

This target creates an image file only. Writing it to a real drive replaces that drive's partition table and contents.

## x86-64 kernel development

From the repository root:

    cd Yumnei
    make x86_64-smoke
    make x86_64-run

The isolated x86-64 target verifies the Multiboot2 32-bit entry, CPU long-mode support, PAE page-table setup, transition into 64-bit mode, and a 64-bit C entry point. The current entry point validates and reports the Multiboot2 memory map over COM1 serial. It does not yet allocate physical memory or enable general-purpose paging; those are later milestones.

The boot banner currently identifies the bootstrap environment as `root`. This is a boot-stage identity label, not an authenticated user account or login system.

## Yumnei packages

Yumnei's initial package archive format is `.ypkg`. The host-side `tools/ypkg.py` utility can create, inspect, verify, and safely extract packages. A package contains a versioned Yumnei header, a JSON manifest, and a compressed file payload. The manifest records package identity, target architecture, dependencies, file sizes, permissions, and SHA-256 checksums.

Build the current x86-64 kernel package with:

    cd Yumnei
    make x86_64-smoke
    make package

This produces `build-x86_64/yumnei-kernel-2.1-x86_64.ypkg`. To inspect or verify it:

    python3 tools/ypkg.py inspect build-x86_64/yumnei-kernel-2.1-x86_64.ypkg
    python3 tools/ypkg.py verify build-x86_64/yumnei-kernel-2.1-x86_64.ypkg

To extract a verified package:

    python3 tools/ypkg.py extract build-x86_64/yumnei-kernel-2.1-x86_64.ypkg ./package-output

This is the package format and build tool foundation, not yet an in-kernel package manager or an installed-app service. Dependency resolution, repository indexes, signatures, installation transactions, and rollback will be added after the VFS and process foundations exist.

## Architecture roadmap

See [`Yumnei/docs/YUMNEI_UPGRADE_PLAN.md`](./Yumnei/docs/YUMNEI_UPGRADE_PLAN.md) for the staged plan covering memory management, interrupts, scheduling, syscalls, YEX, drivers, storage, and the SetOS boundary.

## Legacy system

The existing 32-bit shell, `.capp` runtime, app storage, and drivers remain part of the legacy build during the transition. They are not silently treated as x86-64 or YEX components.

## Windows

The kernel, ISO, and disk-image builds require Linux tooling. On Windows, use WSL and install the required packages:

```sh
sudo apt install -y build-essential grub-common grub2-common grub-pc-bin xorriso mtools e2fsprogs python3 qemu-system-x86
```
