# Yumnei kernel modernization plan

Yumnei is the standalone kernel foundation for SetOS. SetOS is a separate graphical operating system built above Yumnei; the kernel remains independently bootable and does not require SetOS.

## Agreed architecture

- Primary architecture: x86-64.
- Compatibility goal: run 32-bit applications through a deliberate compatibility execution path alongside native 64-bit applications.
- Executable format: custom, versioned `.yex`; it is not an ELF wrapper.
- Application toolchains: Y_, Y++, and Shay target the shared YEX ABI and syscall contract.
- C and assembly remain valid for boot code, kernel internals, drivers, and low-level runtime components.
- SetOS owns the graphical desktop and userland policy. Yumnei provides hardware/resource management and stable kernel interfaces.

## Phase 1 — x86-64 boot foundation

- [x] Multiboot2 32-bit entry and long-mode transition.
- [x] CPUID long-mode check, PAE setup, initial identity map, and 64-bit C entry.
- [x] Early COM1 serial diagnostics and system identification banner.
- [x] Validate the Multiboot2 information block and enumerate its memory-map entries.
- [ ] Move from the temporary 1 GiB identity map to a documented kernel virtual-memory layout.
- [ ] Add repeatable QEMU assertions for the banner and memory-map diagnostics.

Acceptance: QEMU boots in actual 64-bit mode and startup diagnostics report the CPU mode and boot memory map.

## Phase 2 — memory management

- [ ] Reserve the kernel image, bootstrap page tables, stack, and boot information.
- [ ] Implement physical frame allocation/free with exhaustion handling and tests.
- [ ] Implement four-level paging, map/unmap, page permissions, and TLB invalidation.
- [ ] Establish kernel virtual-memory layout and a kernel heap with guarded stacks.
- [ ] Create and destroy isolated process address spaces.

Acceptance: tests prove allocation/free, mapping/unmapping, address-space switching, and user/kernel permission enforcement.

## Phase 3 — CPU, interrupts, and scheduling

- [ ] Implement x86-64 GDT, TSS with privilege-transition stacks, IDT, exception handlers, and interrupt entry/exit.
- [ ] Add APIC timer support; retain legacy PIC only as a temporary fallback.
- [ ] Define 64-bit task contexts and safe preemptive scheduling, blocking, wakeups, and task teardown.
- [ ] Consider SMP only after the single-core interrupt and scheduler model is stable.

## Phase 4 — process and syscall ABI

- [ ] Specify syscall numbers, argument widths, return/error conventions, and ABI versioning.
- [ ] Add validated user-memory copy-in/copy-out.
- [ ] Implement process lifecycle, wait, file descriptors, and basic IPC.
- [ ] Specify native 64-bit execution and the separate 32-bit compatibility path.

## Phase 5 — custom YEX executable format

- [ ] Publish the binary specification: magic, format version, architecture, ABI version, flags, segment table, alignment, entry point, stack, relocations, and extension policy.
- [ ] Implement strict bounds, overflow, and permission validation.
- [ ] Load validated segments into a fresh address space and start a process.
- [ ] Run a compiler-produced YEX application that invokes syscalls and exits.

ELF is not the YEX format.

## Phase 6 — package format and system services

- [x] Define the initial `.ypkg` container and host-side pack/inspect/verify/extract utility.
- [x] Package the x86-64 kernel build from its staged files.
- [ ] Define repository indexes, package signing/trust, and dependency version semantics.
- [ ] Implement transactional install/remove/upgrade and rollback in userland after the VFS exists.
- [ ] Establish a driver model, storage abstractions, VFS, timekeeping, entropy, and logging.

The current package tool is a build-time utility. It is not an in-kernel package manager.

## Phase 7 — SetOS platform boundary

Yumnei provides stable interfaces for framebuffer discovery, input devices, process/memory/filesystem/IPC services, and device access. SetOS separately builds the graphics stack, compositor/window manager, GUI toolkit, desktop shell, file manager, settings, installer, and graphical applications.

## Engineering rules

- Never change `-m32` to `-m64` alone and call it a port.
- Do not claim 32-bit compatibility until a real 32-bit user process executes through the compatibility path.
- Keep YEX custom and independent of ELF.
- Keep SetOS out of the kernel's boot/runtime dependency chain.
- Preserve a bootable milestone and QEMU smoke test at each phase.
- Treat the current root banner as boot-stage identification, not authentication.
