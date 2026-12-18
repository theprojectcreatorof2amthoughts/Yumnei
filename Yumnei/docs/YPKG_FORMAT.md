# YPKG v1 package format

YPKG builds distributable Yumnei packages from `ypkgconf.ypcf`. YPKG is a
host-side build tool; YPT validates and installs the resulting package.

## Container and archive layout

A `.ypkg` file has a 52-byte little-endian container header followed by a
gzip-compressed tar archive. The header contains magic `YPKG`, container
version 1, zero flags, a zero reserved manifest-length field, payload length,
and SHA-256 of the complete tar payload.

The tar archive contains exactly:

```text
GYY.ypkg
|-- ypkgmft.ymft
|-- exp/
|   ^-- gyy.yex
|-- ext/
    |-- yinclude/
    |   ^-- ytdio.hly
    |   ^-- ytderr.hly
    |   ^-- oxy.hly
    |-- ylib/
        ^-- libgyy.a
```

The manifest `ypkgmft.ymft` is UTF-8 JSON generated from the configuration.
It declares package name, version, architecture, description, dependencies,
and each payload's archive path, installation path, size, SHA-256, and mode.
Payload checksums are verified by YPT before installation.

## Installation mapping

| Package path | Yumnei destination |
|---|---|
| `exp/<name>.yex` | `/exf/<name>.yex` |
| `ext/yinclude/<file>` | `/ess/yinclude/<file>` |
| `ext/ylib/<file>` | `/ess/ylib/<file>` |

YPT enforces these mappings; a manifest cannot redirect a payload to an
arbitrary filesystem location. Supported architecture labels are `i686`,
`x86_64`, and `any`. The current YEX v1 runtime is x86-64-only, so YPKG
rejects YEX payloads for i686 packages.

## Configuration

The default configuration filename is `ypkgconf.ypcf`. Example:

```text
$pkgname "gyy"
$version "1.0.0"
$arch "x86_64"
$description "GYY compiler"
$depends "runtime-base"
$usedir "build" #dir#
$outpt "pkgbld" #otp#

!if dir == 0 {
    printf("*dir* is not found!")
    !errcd 1
}
!else {
    !cont
}

!pkgup *.yex => "*otp*/GYY.ypkg"
!pkgup *.hly => "*otp*/GYY.ypkg"
!pkgup *.a => "*otp*/GYY.ypkg"
```

Directory-qualified `!pkgup` patterns are resolved relative to the directory containing `ypkgconf.ypcf`; bare patterns such as `*.yex` are resolved relative to `$usedir`. This allows a single package config to collect executables from `build/`, headers from `yinclude/`, and libraries from `ylib/`. The conditional evaluator skips inactive branches, so `!errcd 1` inside a false branch is not executed.\n\nSupported configuration directives are `$pkgname`, `$version`, `$arch`,
`$description`, `$depends`, `$usedir`, `$outpt`, `!if dir == 0`,
`!if otp == 0`, `!else`, `!cont`, `!errcd`, `printf(...)`, `!cnvrt`,
and `!pkgup`. The current builder accepts YEX files, `.hly`/C-family include
files, and `.a`/ `.lib`/ `.so` libraries. All `!pkgup` rules in one config
must name the same output package.

YPKG does not execute shell commands from configuration files. The optional
`!$ cln:` section is recognized as a cleanup marker, but its shell commands
are not run by the builder.

## YEX conversion limitation

`!cnvrt _EXEC_ -> .yex` is recognized as a requested conversion, but arbitrary
Windows/MSYS2 `.exe` files cannot be converted by renaming or wrapping them.
YEX contains native Yumnei machine code and follows Yumnei's syscall ABI.
Until a compiler emits YEX directly or a real source/compiler backend exists,
YPKG rejects host `.exe`/`.com` inputs when conversion is requested. It can
validate and package an already-built YEX executable.

## Build and install YPKG on CLANG64

From the `Yumnei/` source directory:

```sh
make ypkg
make ypkg-test
make ypkg-install
ypkg build ypkgconf.ypcf
ypkg info pkgbld/GYY.ypkg
```

The default host install location is `/bin/ypkg` in the CLANG64 environment.
Override `BINDIR` when needed. These
targets install the host-side builder; a future native Yumnei YPKG build will
install its executable under `/exf`.

## YPT compatibility

YPT accepts the YPKG v1 container and maps its `exp/` and `ext/` payloads
to the Yumnei filesystem destinations above. The older host-side YPT package
format remains readable for existing test fixtures and packages.
