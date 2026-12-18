# EDFL

EDFL is Yumnei's native terminal editor. It is being implemented from scratch
inside this repository. It replaces YSEdit as the editor shipped with Yumnei;
it is not a port of YSEdit and does not depend on YSEdit at runtime.

## Design

The editing engine lives in `kernel/user/edfl` and is architecture-neutral.
It owns a bounded 64 KiB text buffer and provides insertion, deletion,
backspace, cursor movement, line navigation, loading, and saving through
storage callbacks. The i686 and x86-64 frontends will use the same editing
semantics while using their native input, output, and file APIs.

## Current implementation boundary

The current implementation includes the shared editing engine, a
callback-driven terminal event loop, save/quit handling, and host-side tests.
It is not yet a bootable terminal application: the current YEX v1 ABI exposes
only process exit and console write, while EDFL also needs keyboard input,
file open/read/write, and a terminal drawing adapter. Those interfaces must
be implemented and enforced by the kernel before EDFL can be shipped as a
native program.

## Planned terminal behavior

- `edfl [file]` opens a file, or starts an empty buffer.
- Arrow keys move the cursor; Home/End move within a line.
- Printable input inserts text; Backspace and Delete edit text.
- Save and quit commands are shown in the editor status/help line.
- Unsaved changes require explicit confirmation before discarding.
- File operations go through the Yumnei VFS and Raex authorization checks.
- The same behavior is required on i686 and x86-64.

No editor command, keyboard shortcut, or native-app support is considered
complete until it is implemented and tested in both architecture builds.
