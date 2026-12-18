# General-purpose executable compatibility

## Goal

Yumnei's `.yex` format is the native container and launch format. The goal
is to let users package ordinary x86-64 Windows PE applications and Linux
ELF applications as YEX packages and run them through Yumnei's compatibility
subsystems. This is not satisfied by copying sections into a YEX header.

"General-purpose" means compatibility with documented application ABI
families and their runtime dependencies. It does not mean every executable
from every OS/version will work automatically. Unsupported APIs, drivers,
kernel extensions, hardware access, and incompatible architectures must be
reported explicitly rather than silently producing a broken YEX file.

## Required architecture

YEX must carry an execution-environment declaration, not just a flat code
blob. The container needs a versioned manifest describing:

- source format and machine architecture;
- execution ABI (Yumnei-native, Linux x86-64, or Windows x86-64);
- loadable segments, permissions, virtual addresses, and alignment;
- relocation records or a fully resolved load image;
- interpreter/runtime requirements;
- imported libraries and symbols, including their versions;
- application entry point and process startup metadata;
- required runtime capabilities and resource limits.

The loader must validate every offset, size, address range, dependency, and
relocation before mapping or executing the image. A YEX file must never be
accepted merely because its magic/header is valid.

## Linux ELF compatibility subsystem

The Linux path needs a real ELF loader and Linux x86-64 process ABI:

1. Parse ELF64 headers and program headers; load PT_LOAD segments at their
   requested addresses with page alignment and correct R/W/X permissions.
2. Apply supported relocations and handle ET_EXEC and PIE/ET_DYN address
   randomization. Reject unsupported relocation types.
3. Build the Linux process initial stack (argc, argv, envp, and auxv).
4. Support PT_INTERP and load the requested dynamic linker, then resolve
   DT_NEEDED shared libraries, symbol versions, PLT/GOT relocations, TLS,
   and constructors.
5. Enter programs with the Linux x86-64 calling convention and provide the
   `syscall` instruction ABI, including correct register preservation and
   error returns.
6. Implement Linux process, memory, file, signal, time, threading, and
   synchronization syscalls incrementally. Report ENOSYS for unsupported
   calls. Do not translate Linux syscall numbers into the two-call YEX v1
   ABI and claim general compatibility.

The first useful milestone should target ordinary statically linked ELF64
console applications, followed by dynamically linked glibc and musl programs.
GUI stacks, GPU interfaces, and kernel-dependent software are later scopes.

## Windows PE compatibility subsystem

The Windows path needs an independent PE/COFF loader and Win64 user-mode
environment:

1. Map PE32+ images and apply base relocations.
2. Resolve imports and delay imports from a Yumnei-provided DLL/API set.
3. Provide the required PEB, TEB, process parameters, TLS, and startup state.
4. Implement the Win64 calling convention, exception/unwind handling, and
   structured exception handling.
5. Provide an initial `ntdll`/system-call boundary and compatible
   `kernel32`/base APIs, then expand API coverage by documented DLL and
   symbol sets.
6. Load dependent DLLs and resolve forwarded exports and API-set contracts.

A PE file with imports is not runnable until those imports resolve to
implemented compatible exports. The converter must preserve dependency
metadata and fail with a precise missing-DLL or missing-symbol diagnostic.

## Shared YEX runtime

The runtime must provide isolated process address spaces, page permissions,
user/kernel transitions, per-process stacks, process exit and wait handling,
file descriptors/handles, and a defined error model. Linux and Windows
compatibility must be separate ABI personalities over shared kernel services;
their syscall/API semantics must not be conflated with the native YEX ABI.

The existing x86-64 YEX v1 runtime is a minimal native ABI with only
`exit` and `write`. It is a bootstrap path, not the compatibility runtime.
The i686 build must receive equivalent architecture support before feature
parity is declared.

## Converter contract

The host-side converter is a packaging and validation tool, not an API
translator. It may inspect PE/ELF files, collect dependencies, and create a
YEX container only when the selected Yumnei compatibility runtime can
actually load the declared image and satisfy its imports.

The current `tools/yex.py` PE/ELF code only handles a narrow, freestanding
image subset whose entry code already uses the native YEX v1 ABI. It is
retained as a bootstrap/test-image packer and must not be described as
general-purpose executable conversion. In particular, ordinary Windows
imports and Linux syscalls are not supported by that code.

## Delivery sequence

1. **Format and loader foundation:** version the YEX manifest, add ABI
   personalities and segment/permission metadata, and implement strict
   validation tests.
2. **Linux static ELF:** load PT_LOAD segments, create a Linux process stack,
   enter via the Linux ABI, and implement a tested baseline syscall set.
3. **Linux dynamic ELF:** dynamic linker, shared-library dependency graph,
   relocations, TLS, and libc startup.
4. **Windows PE foundation:** PE mapping, relocations, process environment,
   import resolution, and a deliberately scoped first DLL/API set.
5. **Compatibility expansion:** add APIs and syscalls based on real
   application test suites; test both x86-64 and i686 where the source ABI
   has a supported 32-bit counterpart.

A milestone is complete only when representative real-world applications
build/package, boot in Yumnei, execute, and pass their behavioral tests.
A successful file conversion alone is not proof of runtime compatibility.
