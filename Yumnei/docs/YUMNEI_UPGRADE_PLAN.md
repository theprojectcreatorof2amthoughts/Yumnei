# Yumnei kernel modernization plan

Yumnei is the standalone kernel foundation for SetOS. SetOS is a separate graphical operating system built above Yumnei; the kernel remains independently bootable and does not require SetOS.

## Agreed architecture

- Primary architecture: x86-64.
- Compatibility goal: run 32-bit applications through a deliberate compatibility execution path, alongside native 64-bit applications.
- Executable format: a custom, versioned `.yex` format. YEX is not ELF and must not be an ELF wrapper.
- Application toolchains: Y_, Y++, and Shay compile native applications to the shared YEX ABI and syscall contract.
- C and assembly remain valid implementation languages for boot code, kernel internals, drivers, and low-level runtime components.
- SetOS owns the graphical desktop and userland policy. Yumnei provides hardware/resource management and stable kernel interfaces.

## Verified starting point

The current source is a 32-bit kernel, despite the x86_64 QEMU machine target and some 64-bit structures:

- The Makefile uses `-m32` and links with `elf_i386`.
- The boot entry installs a 32-bit stack and calls C without entering long mode.
- GDT/TSS and interrupt/context code are 32-bit.
- Paging initialization, user-space page-table creation, and mapping are stubs.
- The existing ELF64 loader is incomplete and cannot load isolated processes. It will be replaced by the YEX loader after the memory/process foundations exist.
- The syscall frame and task context use 32-bit registers.

## Phase 1 — x86-64 boot foundation

1. Define the boot protocol and bootloader memory-map contract.
2. Add a 32-bit bootstrap that checks CPUID and long-mode support.
3. Enable PAE, build initial page tables, enable EFER.LME and paging, then far-jump into 64-bit code.
4. Establish a 64-bit stack and call a 64-bit kernel entry point.
5. Replace the linker layout and compiler flags with a consistent x86-64 freestanding target.
6. Keep early serial diagnostics available before the full console is ready.

Acceptance: QEMU boots the kernel in actual 64-bit mode; startup diagnostics report the CPU mode and boot memory map. Do not label the kernel x86-64 before this passes.

## Phase 2 — memory management

- Parse and reserve regions from the bootloader memory map.
- Implement physical frame allocation/free with exhaustion handling.
- Implement four-level paging, map/unmap, page permissions, and TLB invalidation.
- Establish kernel virtual-memory layout and a kernel heap with guarded stacks.
- Create and destroy isolated process address spaces.

Acceptance: tests prove allocation/free, mapping/unmapping, address-space switching, and user/kernel permission enforcement.

## Phase 3 — CPU, interrupts, and scheduling

- Implement x86-64 GDT, TSS with privilege-transition stacks, IDT, exception handlers, and interrupt entry/exit.
- Add APIC timer support; retain legacy PIC only as a temporary fallback.
- Define 64-bit task contexts and safe preemptive scheduling, blocking, wakeups, and task teardown.
- Consider SMP only after the single-core interrupt and scheduler model is stable.

Acceptance: timer-driven preemption works and CPU exceptions produce useful diagnostics.

## Phase 4 — process and syscall ABI

- Specify syscall numbers, argument widths, return/error conventions, and ABI versioning.
- Add validated user-memory copy-in/copy-out; kernel code must not directly trust arbitrary user pointers.
- Implement process lifecycle, wait, file descriptors, and basic IPC.
- Specify native 64-bit execution and the separate 32-bit compatibility path.

Acceptance: unprivileged test processes can use documented syscalls without accessing kernel memory.

## Phase 5 — custom YEX executable format

Publish a binary specification before implementing the loader. Define:

- magic and format version;
- target architecture and YEX ABI version;
- flags, segment table, alignment, entry point, and stack requirements;
- relocation and position-independence policy;
- optional metadata and future extension rules;
- strict bounds, overflow, and permission validation.

The loader must map validated segments into a fresh address space and start a process. ELF is not the YEX format.

Acceptance: a small compiler-produced YEX application loads, runs, invokes syscalls, and exits; malformed files are rejected safely.

## Phase 6 — drivers, storage, and kernel services

- Establish a driver model and QEMU-friendly device discovery.
- Improve block I/O and storage abstractions.
- Implement a VFS with mount points and permissions; keep filesystem drivers separate from app formats.
- Add timekeeping, entropy, logging, and kernel configuration interfaces.

Acceptance: a process can open, read, write, and close files through the syscall ABI.

## Phase 7 — SetOS platform boundary

Yumnei provides stable interfaces for display/framebuffer discovery, input devices, process/memory/filesystem/IPC services, and device access. SetOS separately builds the graphics stack, compositor/window manager, GUI toolkit, desktop shell, file manager, settings, package manager, installer, and graphical applications.

## Engineering rules

- Never change `-m32` to `-m64` alone and call that a 64-bit port.
- Do not claim 32-bit compatibility until a real 32-bit user process executes through the compatibility path.
- Keep YEX custom and independent of ELF.
- Keep SetOS out of the kernel's boot/runtime dependency chain.
- Preserve a bootable milestone and QEMU smoke test at each phase.
