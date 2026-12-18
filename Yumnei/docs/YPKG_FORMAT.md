# Yumnei package format and YPT

Yumnei packages use the `.ypkg` extension. The current reference format is
**YPKG v1**, represented by a gzip-compressed tar archive. The package manager
and archive format are independent of ELF, YEX, SetOS, and host package
managers.

## Archive layout

Each archive contains exactly one `YUMNEI-PACKAGE.json` manifest and one
`payload/<relative-path>` regular file for every manifest file record.
Directories, symbolic links, hard links, devices, duplicate archive entries,
and unlisted payload files are rejected.

The manifest has this structure:

```json
{
  "format": "yumnei-ypkg",
  "format_version": 1,
  "name": "hello",
  "version": "1.0.0",
  "architecture": "x86_64",
  "description": "Example Yumnei application",
  "dependencies": [],
  "files": [
    {
      "path": "exf/hello",
      "sha256": "<64-character SHA-256 hex digest>",
      "mode": 493
    }
  ]
}
```

File paths are relative POSIX paths. Absolute paths, parent traversal,
backslashes, drive prefixes, duplicate paths, and symlink destinations are
invalid. Each payload's SHA-256 digest is checked before installation.
Supported architecture labels are `i686`, `x86_64`, and `any`.

## YPT commands

The current host-side reference tool, `tools/ypt.py`, supports:

- `ypt.py pack DIRECTORY -o FILE.ypkg`
- `ypt.py verify FILE.ypkg`
- `ypt.py info FILE.ypkg`
- `ypt.py ins FILE.ypkg --root ROOTFS`
- `ypt.py ins PACKAGE_NAME --root ROOTFS --refresh`
- `ypt.py remove PACKAGE_NAME --root ROOTFS`
- `ypt.py list --root ROOTFS`
- `ypt.py update --root ROOTFS --arch ARCH`
- `ypt.py search TERM --root ROOTFS --arch ARCH`
- `ypt.py upgrade --root ROOTFS --arch ARCH`

Repository indexes are fetched over HTTPS and verified with Ed25519 signatures
against the configured trusted public key. Package downloads are checked
against the signed index's size and SHA-256 metadata before archive validation.
The package installer tracks file ownership, refuses to overwrite unowned
files, rejects unsafe paths and symlinks, and attempts rollback if an install
transaction fails.

## Native OS integration status

The host-side tool is not the native in-system YPT executable. The current
kernel root filesystem path is read-only, YEX v1 has no file-write or network
syscalls, and Raex is not yet attached to a process table or package-install
syscall. Native YPT requires a writable VFS, process credentials, protected
file operations, networking, and an architecture-neutral userland ABI.

Package archives contain data only. Yumnei must not execute package-provided
install scripts as root. The eventual native installer should validate,
stage, commit, and roll back file operations through the VFS and Raex.
