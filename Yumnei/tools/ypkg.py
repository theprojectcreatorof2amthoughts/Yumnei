#!/usr/bin/env python3
"""Build and inspect Yumnei .ypkg packages (format v1)."""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import struct
import zipfile

MAGIC = b"YPKG"
VERSION = 1
HEADER = struct.Struct("<4sHHIQ32s")
MANIFEST_NAME = "yumnei-package.json"
MAX_MANIFEST = 1024 * 1024
MAX_PACKAGE = 2 * 1024 * 1024 * 1024


def fail(message: str) -> "NoReturn":
    raise SystemExit(f"ypkg: error: {message}")


def safe_member(name: str) -> PurePosixPath:
    path = PurePosixPath(name)
    if not name or path.is_absolute() or any(part in ("", ".", "..") for part in path.parts):
        fail(f"unsafe archive path: {name!r}")
    if "\\" in name or ":" in name:
        fail(f"invalid archive path: {name!r}")
    return path


def load_package(directory: Path) -> tuple[dict, bytes]:
    root = directory.resolve()
    manifest_path = root / MANIFEST_NAME
    if not manifest_path.is_file():
        fail(f"{MANIFEST_NAME} is missing from {root}")
    try:
        metadata = json.loads(manifest_path.read_text(encoding="utf-8"))
    except (OSError, UnicodeError, json.JSONDecodeError) as exc:
        fail(f"cannot read package manifest: {exc}")

    for key in ("name", "version", "architecture"):
        if not isinstance(metadata.get(key), str) or not metadata[key].strip():
            fail(f"manifest field {key!r} must be a non-empty string")

    files = []
    for path in sorted(root.rglob("*")):
        if path.is_symlink():
            fail("symbolic links are not supported: " + str(path.relative_to(root)))
        if path == manifest_path or not path.is_file():
            continue
        relative = path.relative_to(root).as_posix()
        safe_member(relative)
        data = path.read_bytes()
        files.append({
            "path": relative,
            "size": len(data),
            "sha256": hashlib.sha256(data).hexdigest(),
            "mode": path.stat().st_mode & 0o777,
        })

    metadata = dict(metadata)
    metadata["format"] = "ypkg"
    metadata["format_version"] = VERSION
    metadata["files"] = files

    try:
        import io
        buffer = io.BytesIO()
        with zipfile.ZipFile(buffer, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=9) as archive:
            for item in files:
                archive.write(root / item["path"], item["path"])
        payload = buffer.getvalue()
    except OSError as exc:
        fail(f"cannot create package payload: {exc}")
    return metadata, payload


def write_package(directory: Path, output: Path) -> None:
    metadata, payload = load_package(directory)
    manifest = json.dumps(metadata, sort_keys=True, indent=2).encode("utf-8")
    if len(manifest) > MAX_MANIFEST:
        fail("manifest exceeds 1 MiB")
    digest = hashlib.sha256(manifest + payload).digest()
    header = HEADER.pack(MAGIC, VERSION, 0, len(manifest), len(payload), digest)
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_bytes(header + manifest + payload)
    print(f"Created {output} ({len(metadata['files'])} files, {len(payload)} payload bytes)")


def read_package(path: Path) -> tuple[dict, bytes]:
    raw = path.read_bytes()
    if len(raw) < HEADER.size:
        fail("file is shorter than the YPKG header")
    magic, version, flags, manifest_size, payload_size, digest = HEADER.unpack_from(raw)
    if magic != MAGIC:
        fail("not a Yumnei package (missing YPKG magic)")
    if version != VERSION:
        fail(f"unsupported package format version: {version}")
    if flags != 0:
        fail(f"unsupported package flags: 0x{flags:04x}")
    if manifest_size > MAX_MANIFEST or payload_size > MAX_PACKAGE:
        fail("declared package component exceeds safety limits")
    expected_size = HEADER.size + manifest_size + payload_size
    if expected_size != len(raw):
        fail("package length does not match its header")
    manifest_bytes = raw[HEADER.size:HEADER.size + manifest_size]
    payload = raw[HEADER.size + manifest_size:]
    if hashlib.sha256(manifest_bytes + payload).digest() != digest:
        fail("package SHA-256 integrity check failed")
    try:
        metadata = json.loads(manifest_bytes.decode("utf-8"))
    except (UnicodeError, json.JSONDecodeError) as exc:
        fail(f"invalid package manifest: {exc}")
    if metadata.get("format") != "ypkg" or metadata.get("format_version") != VERSION:
        fail("manifest format/version does not match package header")
    if not isinstance(metadata.get("files"), list):
        fail("manifest files must be an array")
    return metadata, payload


def verify_package(path: Path) -> None:
    metadata, payload = read_package(path)
    import io
    try:
        with zipfile.ZipFile(io.BytesIO(payload), "r") as archive:
            actual = set(archive.namelist())
            expected = set()
            for item in metadata["files"]:
                if not isinstance(item, dict) or not isinstance(item.get("path"), str):
                    fail("invalid file record in manifest")
                name = item["path"]
                safe_member(name)
                expected.add(name)
                info = archive.getinfo(name)
                data = archive.read(name)
                if len(data) != item.get("size") or hashlib.sha256(data).hexdigest() != item.get("sha256"):
                    fail(f"file integrity mismatch: {name}")
            if actual != expected:
                fail("archive contents do not match manifest file list")
    except (zipfile.BadZipFile, KeyError, OSError) as exc:
        fail(f"invalid package payload: {exc}")
    print(f"Verified {metadata['name']} {metadata['version']} ({len(expected)} files)")


def inspect_package(path: Path) -> None:
    metadata, _ = read_package(path)
    print(f"{metadata.get('name')} {metadata.get('version')}")
    print(f"Architecture: {metadata.get('architecture')}")
    print(f"Description: {metadata.get('description', '')}")
    print(f"Dependencies: {', '.join(metadata.get('dependencies', [])) or '(none)'}")
    print("Files:")
    for item in metadata["files"]:
        print(f"  {item['path']} ({item['size']} bytes)")


def extract_package(path: Path, destination: Path) -> None:
    metadata, payload = read_package(path)
    verify_package(path)
    root = destination.resolve()
    root.mkdir(parents=True, exist_ok=True)
    import io
    with zipfile.ZipFile(io.BytesIO(payload), "r") as archive:
        for item in metadata["files"]:
            relative = safe_member(item["path"])
            target = (root / Path(*relative.parts)).resolve()
            if target != root and root not in target.parents:
                fail(f"archive path escapes destination: {item['path']}")
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(archive.read(item["path"]))
            mode = item.get("mode", 0o644)
            if not isinstance(mode, int) or mode < 0 or mode > 0o777:
                fail(f"invalid file mode: {item['path']}")
            os.chmod(target, mode & 0o755)
    print(f"Extracted {metadata['name']} to {root}")


def main() -> None:
    parser = argparse.ArgumentParser(prog="ypkg", description="Yumnei package builder and inspector")
    sub = parser.add_subparsers(dest="command", required=True)
    pack = sub.add_parser("pack", help="build a .ypkg from a package directory")
    pack.add_argument("directory", type=Path)
    pack.add_argument("-o", "--output", required=True, type=Path)
    for name in ("inspect", "verify"):
        command = sub.add_parser(name)
        command.add_argument("package", type=Path)
    extract = sub.add_parser("extract", help="safely extract a verified package")
    extract.add_argument("package", type=Path)
    extract.add_argument("-C", "--directory", required=True, type=Path)
    args = parser.parse_args()

    try:
        if args.command == "pack":
            write_package(args.directory, args.output)
        elif args.command == "inspect":
            inspect_package(args.package)
        elif args.command == "verify":
            verify_package(args.package)
        elif args.command == "extract":
            extract_package(args.package, args.directory)
    except OSError as exc:
        fail(str(exc))


if __name__ == "__main__":
    main()
