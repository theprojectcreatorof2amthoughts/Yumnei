# YPKG package format, version 1

A `.ypkg` file is a package archive for Yumnei. Version 1 is a host-build and distribution format; the kernel does not parse or install packages yet.

## Container layout

All integers are little-endian.

| Offset | Size | Meaning |
|---:|---:|---|
| 0 | 8 | Magic bytes: `YUMPKG1\0` |
| 8 | 4 | UTF-8 JSON manifest length |
| 12 | 8 | Compressed payload length |
| 20 | variable | Manifest JSON |
| following | variable | gzip-compressed tar payload |

The header is 20 bytes. Readers must reject unknown magic, unsupported manifest versions, truncated sections, oversized sections, and trailing bytes.

## Manifest

The manifest is UTF-8 JSON with these required fields:

- `format`: integer `1`.
- `name`, `version`, `arch`, `description`: non-empty strings.
- `depends`: array of dependency declaration strings.
- `files`: array of records with `path`, `size`, `sha256`, and `mode`.

Paths are relative POSIX paths, limited to 100 UTF-8 bytes in version 1. Absolute paths, parent traversal, duplicate paths, links, and non-regular files are rejected. File hashes are SHA-256 over uncompressed file bytes. Modes are limited to permission bits (`0o000` through `0o777`).

## Security and installation boundary

The reference `tools/ypkg.py` utility verifies every payload file against the manifest before extraction. It does not follow symlinks and refuses to extract into a non-empty destination. Version 1 has no signature or trusted publisher chain: a checksum detects corruption, not a malicious publisher.

Repository indexes, signature verification, dependency solving, install/remove transactions, rollback, and permission policy remain future userland services. They are not part of the current boot kernel.
