# Yumnei package format and package manager

## Goals

Yumnei packages use the `.ypkg` extension. The format is independent of ELF,
YEX, SetOS, and any host package manager. Package metadata is declarative;
installation policy belongs to the Yumnei package manager, not to the archive.

## YPKG v1 binary layout

All integer fields are little-endian. The fixed 52-byte header is:

| Offset | Size | Field |
|---:|---:|---|
| 0 | 4 | ASCII magic `YPKG` |
| 4 | 2 | format version (1) |
| 6 | 2 | flags (must be zero in v1) |
| 8 | 4 | UTF-8 JSON manifest length |
| 12 | 8 | ZIP payload length |
| 20 | 32 | SHA-256 of manifest bytes followed by payload bytes |

The manifest follows the header, then the ZIP payload. V1 uses ZIP/Deflate
only as a container for package files; the outer YPKG header, metadata,
versioning, and integrity contract are Yumnei-specific. Packages are limited
to a 1 MiB manifest and a 2 GiB payload by the reference host tool.

## Manifest

A source package directory contains `yumnei-package.json`:

```json
{
  "name": "hello",
  "version": "1.0.0",
  "architecture": "x86_64",
  "description": "Example Yumnei application",
  "dependencies": []
}
```

The packer adds `format`, `format_version`, and a `files` array. Every file
record contains its relative POSIX path, byte size, SHA-256, and permission
bits. Absolute paths, parent traversal, drive prefixes, and backslashes are
invalid. Symbolic links are not followed into the package.

## Package manager contract

The intended in-system command is `ypkg`:

- `ypkg install <name-or-file.ypkg>` resolves dependencies, verifies the
  package, stages files, and commits installation metadata atomically.
- `ypkg remove <name>` removes only files owned by that package and refuses
  to remove files still owned by another installed package.
- `ypkg list` lists installed packages and versions.
- `ypkg search <term>` searches configured repository indexes.
- `ypkg update` refreshes repository indexes.
- `ypkg upgrade` plans and applies compatible package upgrades.

Repository indexes must be versioned and signed in a later phase. A SHA-256
digest detects corruption but is not publisher authentication. The kernel
must never execute package-provided install scripts as root. Installation is
data extraction plus validated metadata, with rollback on failure.

## Reference host tool

`tools/ypkg.py` currently supports:

- `pack DIRECTORY -o FILE.ypkg`
- `inspect FILE.ypkg`
- `verify FILE.ypkg`
- `extract FILE.ypkg -C DIRECTORY`

This is a build/validation tool, not yet the in-kernel package manager. Native
installation becomes available after the x86-64 VFS, user process model,
permissions, and YEX loader are implemented.
