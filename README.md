# Yumnei

Yumnei is an independently bootable kernel project and the kernel foundation for SetOS, a separate graphical operating system.

**Architecture status:** the current implementation is still a 32-bit x86 kernel. The x86-64 port is a staged engineering goal, not a completed feature. The kernel will move to native x86-64 with a deliberate 32-bit application compatibility path. Its future application format is the custom, versioned `.yex` format shared by Y_, Y++, and Shay; YEX is not ELF.

The verified modernization roadmap is in [`Yumnei/docs/YUMNEI_UPGRADE_PLAN.md`](./Yumnei/docs/YUMNEI_UPGRADE_PLAN.md).

## Build and boot

From the `Yumnei` directory:

    make

This currently builds the existing 32-bit kernel as `krnl.elf`; the x86-64 transition is not complete yet. To create a bootable GRUB2 ISO
containing the kernel, run:

    make install-image

The generated `yumnei.iso` can boot Yumnei from a virtual CD or USB
drive. The target stages the built kernel and the repository's GRUB
configuration automatically; it does not write to a physical drive. To boot
the ISO in QEMU with the persistent app data disk attached, run:

    make run-iso

The ISO build requires `grub-mkrescue` and `xorriso` in addition to the kernel
build tools.

To build a bootable raw hard-drive image containing Yumnei, run:

    make disk-image

The generated `Yumnei/yumnei-hdd.img` includes a GRUB BIOS bootloader,
an ext2 system partition, and the current kernel. Test it in QEMU with:

    make run-disk-image

This target only creates an image file; it never writes to a physical disk.
Writing that image to a real drive replaces its partition table and contents,
so verify the destination device carefully and keep a backup. The image build
requires `grub-install`, the GRUB i386-pc modules, and `mke2fs`.

## x86-64 bootstrap development

The legacy default build remains 32-bit while the x86-64 transition is developed
and tested independently. From the repository root, build the long-mode
bootstrap image with:

    cd Yumnei
    make x86_64-smoke

To boot the GRUB ISO in QEMU and view its serial diagnostics:

    make x86_64-run

This smoke target verifies the Multiboot2 32-bit entry, CPU long-mode support,
PAE page-table setup, transition into 64-bit mode, and a 64-bit C entry point.
It is an isolated first milestone, not yet the full kernel port: paging,
interrupts, memory management, scheduling, and the existing user runtime have
not been migrated to x86-64.

## noVNC

A local noVNC setup is available in `novnc/`.

To launch a virtual X desktop and expose it through noVNC:

    cd novnc
    ./start_novnc.sh

Then open the forwarded browser URL for port `6080`.

If your workspace requires a specific VNC target instead of the built-in virtual desktop, use:
```bash
    cd novnc
8
```
All of this is if you want to run ```qemu``` in Github CodeSpaces, YOU DO NOT HAVE TO DO THIS IN WINDOWS OR GUI LINUX!
## Structure

- `kernel/` — kernel subsystem sources
- `appcompiler/` - the `commandline.capp` compiling folder
- `tools/` - the tools used
- `maincompiler.c` — root startup wrapper that begins kernel execution
- `Makefile` — build rules for the OS image
- `linker.ld` — bare-metal linker layout for the kernel

## Keyboard and `.capp` shell

The keyboard driver handles PS/2 IRQ1 scancodes and buffers translated
characters for the shell and applications. Blocking reads halt until an
interrupt arrives instead of busy-spinning. In headless QEMU runs, shell input
is also read from COM1 so typing into the `make run` terminal works. The
32-bit `int 0x80` interface uses i386-style `read`, `write`, and `exit`
syscall numbers; `read` accepts standard input (file descriptor 0).
The current boot shell is the C-backed `shell.capp` application, implemented in
[`Yumnei/kernel/apps/shell.c`](./Yumnei/kernel/apps/shell.c) and launched
through the `.capp` runtime. The current legacy C apps are compiled into the kernel and
registered with that runtime; the appcompiler's packaged `.capp` files use the
separate record-based format.

## Number guessing game and hard-drive app storage

`number_guess.capp` is an interactive number-guessing game, built from
`Yumnei/appcompiler/number_guess.c`. Run it directly from the shell with:

    number_guess.capp

`make run` creates and attaches a dedicated 16 MiB QEMU IDE data disk at
`Yumnei/yumnei-data.img`. This is persistent app storage, not a
partitioner or a full-OS installer. The kernel mounts only a compatible
Yumnei app volume; missing, unformatted, or incompatible disks are left
untouched.

Install the game from the shell:

    INSTALL number_guess.capp

List installed apps with `DIR HDD:/APPS`, then launch the installed copy:

    RUN HDD:/APPS/number_guess.capp

The image is retained across runs, and `make clean` does not remove it. To
create a separate data disk manually, use
`python3 Yumnei/tools/create_data_disk.py <image-path>`; the tool refuses
to overwrite an existing image.

## cappytxt

The native `cappytxt.capp` editor can create and edit text files on the
persistent HDD app volume:

    cappytxt.capp HDD:/notes.txt

Type text one line at a time. `:w` saves, `:wq` saves and exits, `:q` exits
without saving, and `:clear` empties the buffer. Files can use any filename
extension; this is a text editor, not a binary editor. The current editor
buffer is limited to 4096 bytes, and the HDD app volume has twelve 64 KiB
file slots shared by apps and ordinary files.

## ZayFlight simulator

`zayflight.capp` is a packaged interactive text flight simulator. Build from
the `Yumnei/` directory, boot the OS, and enter this command at the shell:

    zayflight.capp

Use W/S to pitch, A/D to bank, +/- to change throttle, F to toggle flaps, G
to toggle landing gear, H to level the aircraft, and Q to exit. Each command
advances the simulation by five seconds. The simulator is packaged into the
kernel along with the other `.capp` applications.

The keyboard driver supports both PS/2 input (including v86) and COM1 serial
input for headless QEMU sessions.

## Windows note

The kernel, ISO, and hard-drive image builds require Linux tools. On Windows,
use WSL and install the required packages:

```bash
sudo apt install -y build-essential grub-common grub2-common grub-pc-bin xorriso mtools e2fsprogs python3 qemu-system-x86
```

Install WSL from PowerShell with `wsl --install` if it is not already set up.
