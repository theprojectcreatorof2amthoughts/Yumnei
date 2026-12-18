<img width="256" height="256" alt="ylogy" src="https://github.com/user-attachments/assets/13a2e50c-3f32-4557-8b08-6db9a062384c" />

# Yumnei

Yumnei is an independently bootable operating system and the kernel foundation for SetOS, a separate graphical operating system.

**Current system:** Yumnei V2.1, targeting native x86-64 execution, the YEX v1 application format, and YPKG v1 packages. YNU Systems is the distributor. The 32-bit CAPP implementation is retained only as an explicitly selected legacy build; it is not the default system and is not part of the V2.1 userland.

The V2.1 system direction is documented in [YUMNEI_V2.1_PLAN.md](./Yumnei/docs/YUMNEI_V2.1_PLAN.md). The implementation status document distinguishes working components from planned facilities.

## Build and boot

From the `Yumnei` directory:

    make

This builds the V2.1 x86-64 Limine ISO and its ext2 data disk:

    make install-image

Run the system in QEMU:

    make run

Build or run the V2.1 kernel separately:

    make x86_64-smoke
    make x86_64-run

The default console uses VGA text output and PS/2 keyboard input. COM1 output is an optional, bounded diagnostic mirror; neither booting nor shell interaction depends on serial input.

## Legacy 32-bit build

The previous 32-bit CAPP system is no longer the default. It can still be built explicitly while old source is being retired:

    make legacy

Do not use the legacy target to build or test Yumnei V2.1.

## Yumnei V2.1 package format

Yumnei packages use the custom `.ypkg` archive format. The reference host tool can build, inspect, verify, and extract packages:

    python3 Yumnei/tools/ypkg.py pack package-directory -o hello.ypkg
    python3 Yumnei/tools/ypkg.py inspect hello.ypkg
    python3 Yumnei/tools/ypkg.py verify hello.ypkg
    python3 Yumnei/tools/ypkg.py extract hello.ypkg -C staging

See [YPKG_FORMAT.md](./Yumnei/docs/YPKG_FORMAT.md). This is currently a host-side packaging tool; native package-management commands still require the V2.1 kernel and userland foundations.

## SetOS

SetOS is a separate graphical operating system built on top of Yumnei. Yumnei does not depend on SetOS to boot or operate.
