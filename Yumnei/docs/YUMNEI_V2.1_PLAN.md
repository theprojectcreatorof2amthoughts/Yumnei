# Yumnei V2.1 direction

## System identity

- Product: Yumnei V2.1
- Distributor: YNU Systems
- Kernel architecture target: x86-64
- Native application format: YEX
- Package archive: YPKG v1 (`.ypkg`)
- Desktop operating system: SetOS, developed separately above Yumnei

The boot banner and shell identity are separate from the kernel ABI. The
kernel must not hardcode YSEdit, LSF, GYY, or the package manager as built-in
commands. They are userland tools that communicate through stable syscalls.

## Desired command experience

```text
user: root

Yumnei V2.1
Distributed by YNU Systems

root$user: ysedit main.ysrc
root$user: lsf main.ysrc
root$user: gyy -Wall -Wextra -O2 -o main main.ysrc
root$user: ./main
HI!
root$user: ls
main.yex
root$user:
```

The intended compilation pipeline is:

1. YSEdit saves source text to the filesystem.
2. LSF prints source with stable line numbers.
3. GYY parses and compiles Y_ source against the Yumnei YEX ABI.
4. GYY writes `main.yex`; it does not produce a host ELF executable.
5. The shell resolves `./main` to `main.yex` (or the user may execute
   `./main.yex` explicitly).
6. The kernel validates the YEX header and segments, creates an isolated
   address space, and starts the process.
7. `writescrn` uses the documented YEX syscall ABI to write to stdout.

This pipeline is a target specification, not a claim that these commands
already run inside the current boot image.

## Kernel milestones

1. Boot protocol validation and Multiboot2 memory-map discovery (started).
2. Physical frame allocator, reserving kernel image, bootstrap page tables,
   stack, and boot information.
3. x86-64 virtual memory, kernel heap, and isolated address spaces.
4. x86-64 GDT/TSS/IDT, exceptions, timer, and scheduler.
5. Versioned syscall ABI with safe user-memory access and file descriptors.
6. VFS and persistent filesystem on the x86-64 kernel.
7. YEX v1 specification and loader.
8. Native shell, process execution, and userland tools.
9. YPKG repository metadata, dependency resolution, atomic install/remove,
   and package database.
10. SetOS graphical services and desktop, remaining outside the kernel.

Do not enable a shell command in the banner until the corresponding executable
exists in the system image and can run through the native process ABI.
