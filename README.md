<img width="256" height="256" alt="ylogy" src="https://github.com/user-attachments/assets/13a2e50c-3f32-4557-8b08-6db9a062384c" />


# Yumnei

Yumnei is an independently bootable kernel project and the kernel foundation for SetOS, a separate graphical operating system.

**Architecture status:** the current default kernel is still a 32-bit x86 implementation. The x86-64 port is a staged engineering effort. The target is native x86-64 with a deliberate 32-bit application compatibility path. The future application format is custom, versioned `.yex`; YEX is not ELF.

The modernization roadmap is in [YUMNEI_UPGRADE_PLAN.md](./Yumnei/docs/YUMNEI_UPGRADE_PLAN.md), and the V2.1 userland direction is in [YUMNEI_V2.1_PLAN.md](./Yumnei/docs/YUMNEI_V2.1_PLAN.md).

## Build and boot

From the `Yumnei` directory:

    make

This builds the existing legacy 32-bit kernel as `krnl.elf`. To create a bootable GRUB2 ISO, run:

    make install-image

To boot it in QEMU with the persistent app data disk attached:

    make run-iso

The ISO build requires `grub-mkrescue` and `xorriso`.

To build a raw hard-drive image:

    make disk-image

To test it in QEMU:

    make run-disk-image

These targets create image files and do not write to a physical drive.

## x86-64 bootstrap development

From the repository root:

    cd Yumnei
    make x86_64-smoke
    make x86_64-run

The separate smoke target verifies the Multiboot2 32-bit entry, CPU long-mode support, PAE setup, transition into 64-bit mode, and the 64-bit C entry point. The V2.1 bootstrap now validates the Multiboot2 information block and prints the bootloader memory map with bounds checks. It does not yet allocate frames, initialize the full x86-64 kernel, or launch user processes.

## Yumnei V2.1 package format

Yumnei packages use the custom `.ypkg` archive format. The reference host tool can build, inspect, verify, and extract packages:

    python3 Yumnei/tools/ypkg.py pack package-directory -o hello.ypkg
    python3 Yumnei/tools/ypkg.py inspect hello.ypkg
    python3 Yumnei/tools/ypkg.py verify hello.ypkg
    python3 Yumnei/tools/ypkg.py extract hello.ypkg -C staging

See [YPKG_FORMAT.md](./Yumnei/docs/YPKG_FORMAT.md). This is currently a host-side packaging tool and format specification, not yet an in-kernel package manager. Native install/remove/list/search/update commands require the x86-64 VFS and userland process foundation.

## Legacy shell and applications

The existing 32-bit build retains its C-backed shell and `.capp` runtime while the new architecture is developed. The old runtime is not the YEX ABI and is not being presented as the V2.1 native userland.

## SetOS

SetOS is a separate graphical operating system built on top of Yumnei. The kernel does not depend on SetOS for booting or runtime operation.
