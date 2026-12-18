# Yumnei V2.1 implementation status

This document distinguishes facilities present in the current x86-64 boot path from host-side tools and planned kernel work. A source file or interface alone is not counted as a working OS feature.

## Working in the current V2.1 boot path

| Component | Current implementation | Remaining limitations |
| --- | --- | --- |
| Boot | Limine Multiboot2 handoff, x86-64 long-mode entry, boot magic validation, and bounded memory-map parsing | No general physical frame allocator or complete memory manager |
| Console | 80x25 VGA text console, hardware cursor, clear, backspace, tab, newline, and scrolling | Text mode only; no framebuffer/graphics console yet. COM1 is an optional bounded diagnostic mirror |
| Keyboard | Shared PS/2 Set-1 polling driver used by the x86-64 shell; shift, caps lock, punctuation, Enter, Tab, and Backspace translation | No USB HID support; active x86-64 path polls rather than relying on keyboard IRQs |
| Storage | ATA primary-master disk detection, MBR partition discovery, and ext2 mount | Current block driver is limited to the supported ATA device/partition layout |
| Root filesystem | ext2 path lookup, file reads, directory listing, and working-directory changes; the rootfs provides `/exf`, `/ess`, and `/home/root` | No kernel file-write API or complete POSIX-style VFS |
| Native execution | YEX v1 validation, x86-64 user entry, and `write` / `exit` syscall handling | One static user image/stack at a time; no scheduler, concurrent processes, or complete per-process address-space isolation |
| Native shell | V2.1 banner and prompt; `ls`, `cd`, `pwd`, `cat`, `whoami`, `uname`, `echo`, `clear`, `help`, `exit`, and local `./program` YEX execution | YSEdit, LSF, GYY, YPT, and other tools must be installed as native userland executables before they are exposed as commands |
| Package format | Host-side YPKG v1 pack, inspect, verify, and extract tooling | Native package manager, repository transactions, dependency resolution, and kernel integration are not complete |

The x86-64 kernel and parser tests build in CI. The QEMU smoke test boots the V2.1 image, injects shell input through the emulated PS/2 keyboard, reads the root filesystem, and runs the sample YEX program. The VGA text path is the primary display path; COM1 is not used for keyboard input or shell interaction.

## Host-side tools and partial subsystems

| Component | Current status | Not yet provided by the running kernel |
| --- | --- | --- |
| YPT | Host-side package tooling with index/archive verification and package operations | Native executable, TLS integration, and atomic filesystem transactions |
| Raex | Capability definitions and a tested policy primitive | Kernel credentials, process capabilities, authentication, launch mediation, and audit |
| Network core | Portable Ethernet II / IPv4 / UDP parser with host tests | PCI/DMA, NIC drivers, ARP, TCP, routing, DHCP, DNS, sockets, and kernel integration |
| Wi-Fi manager | Host-side secure profile management | Supported chipset driver, firmware, scanning, association, and WPA supplicant |
| TLS certificates | Host-side certificate import and validation tooling | Native TLS stack, trusted CA update lifecycle, and socket integration |
| Yumn-ins | Host-side staging tool for already-mounted target filesystems | Partitioning, formatting, root discovery, and a complete native installer |

## V2.1 boundaries

- Yumnei V2.1's native kernel and application target is x86-64.
- YEX is the native application format. The older 32-bit CAPP source/build is isolated behind explicit legacy targets and is not part of the default V2.1 build.
- The kernel does not hardcode YSEdit, LSF, GYY, or the package manager as built-in commands. They belong in native userland and should only be advertised once their executables run through the YEX ABI.
- SetOS is a separate graphical operating system above Yumnei; it is not required for the kernel to boot.
