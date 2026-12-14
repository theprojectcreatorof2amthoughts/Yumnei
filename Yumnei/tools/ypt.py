#!/usr/bin/env python3
"""Yumnei package staging tool (host-side bootstrap implementation).

This tool manages a selected Yumnei root filesystem. It never writes to the
host's / unless the caller explicitly supplies --root /. Target-side ypt will
use the same package metadata and database format once the native userland
runtime exists.
"""
from __future__ import annotations

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import sys
import tarfile
import tempfile

MANIFEST = "YUMNEI-PACKAGE.json"
DB = Path("var/lib/ypt/installed.json")
FORMAT = "yumnei-ypkg"
VERSION = 1


def fail(message: str) -> "NoReturn":
    raise SystemExit(f"ypt: error: {message}")


def safe_relative(value: str) -> PurePosixPath:
    path = PurePosixPath(value)
    if path.is_absolute() or not path.parts or any(p in ("", ".", "..") for p in path.parts):
        fail(f"unsafe package path: {value!r}")
    if "\\" in value or "\0" in value:
        fail(f"invalid package path: {value!r}")
    return path


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    return digest.hexdigest()


def read_manifest(raw: bytes) -> dict:
    try:
        data = json.loads(raw)
    except (UnicodeDecodeError, json.JSONDecodeError) as exc:
        fail(f"invalid package manifest: {exc}")
    if data.get("format") != FORMAT or data.get("format_version") != VERSION:
        fail("unsupported package format/version")
    for key in ("name", "version", "architecture", "files"):
        if key not in data:
            fail(f"manifest is missing {key!r}")
    if not isinstance(data["files"], list) or not data["files"]:
        fail("manifest files must be a non-empty list")
    seen = set()
    for item in data["files"]:
        if not isinstance(item, dict) or not {"path", "sha256"} <= item.keys():
            fail("each file entry needs path and sha256")
        rel = str(safe_relative(item["path"]))
        if rel in seen:
            fail(f"duplicate package path: {rel}")
        seen.add(rel)
    return data


def read_package(archive: Path) -> tuple[dict, dict[str, bytes]]:
    try:
        with tarfile.open(archive, "r:gz") as tar:
            members = tar.getmembers()
            by_name = {m.name: m for m in members}
            if MANIFEST not in by_name or not by_name[MANIFEST].isfile():
                fail(f"{archive}: missing {MANIFEST}")
            manifest_file = tar.extractfile(by_name[MANIFEST])
            assert manifest_file is not None
            manifest = read_manifest(manifest_file.read())
            payload: dict[str, bytes] = {}
            expected = {str(safe_relative(x["path"])): x["sha256"] for x in manifest["files"]}
            for name, digest in expected.items():
                member_name = "payload/" + name
                member = by_name.get(member_name)
                if member is None or not member.isfile():
                    fail(f"package payload is missing {name}")
                stream = tar.extractfile(member)
                assert stream is not None
                content = stream.read()
                actual = hashlib.sha256(content).hexdigest()
                if actual != digest:
                    fail(f"checksum mismatch: {name}")
                payload[name] = content
            for member in members:
                if not (member.name == MANIFEST or member.name.startswith("payload/")):
                    fail(f"unexpected archive entry: {member.name}")
                if member.issym() or member.islnk() or member.isdev():
                    fail(f"unsupported archive entry type: {member.name}")
            return manifest, payload
    except (tarfile.TarError, OSError) as exc:
        fail(f"cannot read {archive}: {exc}")


def load_db(root: Path) -> dict:
    path = root / DB
    if not path.exists():
        return {"format": "yumnei-ypt-db", "version": 1, "packages": {}}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read package database: {exc}")
    if data.get("format") != "yumnei-ypt-db" or data.get("version") != 1:
        fail("unsupported package database")
    return data


def save_db(root: Path, db: dict) -> None:
    path = root / DB
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix="installed.", dir=path.parent)
    try:
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(db, stream, indent=2, sort_keys=True)
            stream.write("\n")
        os.replace(temporary, path)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def cmd_pack(args: argparse.Namespace) -> None:
    source = args.directory.resolve()
    metadata_path = source / "package.json"
    if not metadata_path.is_file():
        fail(f"{metadata_path} is required")
    try:
        metadata = json.loads(metadata_path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read package.json: {exc}")
    files = metadata.get("files", [])
    if not files:
        fail("package.json must list at least one file")
    entries = []
    contents = {}
    for value in files:
        rel = safe_relative(value)
        file_path = source.joinpath(*rel.parts)
        if not file_path.is_file() or file_path.is_symlink():
            fail(f"not a regular package file: {value}")
        contents[str(rel)] = file_path.read_bytes()
        entries.append({"path": str(rel), "sha256": hashlib.sha256(contents[str(rel)]).hexdigest()})
    manifest = {
        "format": FORMAT, "format_version": VERSION,
        "name": metadata.get("name", ""), "version": metadata.get("version", ""),
        "architecture": metadata.get("architecture", "x86_64"),
        "description": metadata.get("description", ""),
        "dependencies": metadata.get("dependencies", []),
        "files": entries,
    }
    if not manifest["name"] or not manifest["version"]:
        fail("package.json requires name and version")
    output = args.output or Path(f'{manifest["name"]}-{manifest["version"]}.ypkg')
    output.parent.mkdir(parents=True, exist_ok=True)
    with tarfile.open(output, "w:gz") as tar:
        encoded = json.dumps(manifest, indent=2, sort_keys=True).encode()
        import io
        info = tarfile.TarInfo(MANIFEST)
        info.size = len(encoded)
        info.mode = 0o644
        tar.addfile(info, io.BytesIO(encoded))
        for name, content in contents.items():
            info = tarfile.TarInfo("payload/" + name)
            info.size = len(content)
            info.mode = 0o755 if name.startswith("exf/") else 0o644
            tar.addfile(info, io.BytesIO(content))
    print(f"created {output} ({manifest['name']} {manifest['version']})")


def cmd_verify(args: argparse.Namespace) -> None:
    manifest, payload = read_package(args.package)
    print(f"verified {manifest['name']} {manifest['version']} ({len(payload)} files)")


def cmd_info(args: argparse.Namespace) -> None:
    manifest, _ = read_package(args.package)
    print(f'{manifest["name"]} {manifest["version"]}')
    print(f'Architecture: {manifest["architecture"]}')
    print(f'Description: {manifest.get("description", "")}')
    print(f'Files: {len(manifest["files"])}')
    deps = manifest.get("dependencies", [])
    print("Dependencies: " + (", ".join(deps) if deps else "none"))


def cmd_ins(args: argparse.Namespace) -> None:
    root = args.root.resolve()
    manifest, payload = read_package(args.package)
    db = load_db(root)
    name = manifest["name"]
    if name in db["packages"] and not args.replace:
        fail(f"{name} is already installed (use --replace)")
    for rel in payload:
        destination = root.joinpath(*safe_relative(rel).parts)
        if destination.exists() and rel not in db["packages"].get(name, {}).get("files", []):
            fail(f"refusing to overwrite existing file: /{rel}")
    written = []
    try:
        for rel, content in payload.items():
            destination = root.joinpath(*safe_relative(rel).parts)
            destination.parent.mkdir(parents=True, exist_ok=True)
            if destination.is_symlink():
                fail(f"refusing to follow symlink: /{rel}")
            destination.write_bytes(content)
            written.append(destination)
    except Exception:
        for path in written:
            path.unlink(missing_ok=True)
        raise
    db["packages"][name] = {
        "version": manifest["version"], "architecture": manifest["architecture"],
        "files": sorted(payload), "dependencies": manifest.get("dependencies", []),
    }
    save_db(root, db)
    print(f"installed {name} {manifest['version']} into {root}")


def cmd_remove(args: argparse.Namespace) -> None:
    root = args.root.resolve()
    db = load_db(root)
    name = args.name
    package = db["packages"].get(name)
    if package is None:
        fail(f"{name} is not installed")
    dependents = [n for n, p in db["packages"].items() if name in p.get("dependencies", [])]
    if dependents and not args.force:
        fail(f"required by: {', '.join(sorted(dependents))}")
    for rel in package["files"]:
        path = root.joinpath(*safe_relative(rel).parts)
        if path.is_symlink():
            path.unlink()
        elif path.is_file():
            path.unlink()
    del db["packages"][name]
    save_db(root, db)
    print(f"removed {name}")


def cmd_list(args: argparse.Namespace) -> None:
    db = load_db(args.root.resolve())
    if not db["packages"]:
        print("No packages installed.")
        return
    for name, item in sorted(db["packages"].items()):
        print(f'{name} {item["version"]} [{item["architecture"]}]')


def build_parser() -> argparse.ArgumentParser:
    parser = argparse.ArgumentParser(prog="ypt", description="Yumnei package manager")
    sub = parser.add_subparsers(dest="command", required=True)
    pack = sub.add_parser("pack", help="build a .ypkg archive from a package directory")
    pack.add_argument("directory", type=Path)
    pack.add_argument("-o", "--output", type=Path)
    pack.set_defaults(func=cmd_pack)
    for name, func, help_text in (
        ("verify", cmd_verify, "verify package contents and checksums"),
        ("info", cmd_info, "show package metadata"),
    ):
        item = sub.add_parser(name, help=help_text)
        item.add_argument("package", type=Path)
        item.set_defaults(func=func)
    ins = sub.add_parser("ins", help="install a package into a Yumnei root filesystem")
    ins.add_argument("package", type=Path)
    ins.add_argument("--root", type=Path, required=True, help="target Yumnei root filesystem")
    ins.add_argument("--replace", action="store_true")
    ins.set_defaults(func=cmd_ins)
    remove = sub.add_parser("remove", help="remove an installed package")
    remove.add_argument("name")
    remove.add_argument("--root", type=Path, required=True)
    remove.add_argument("--force", action="store_true")
    remove.set_defaults(func=cmd_remove)
    listing = sub.add_parser("list", help="list installed packages")
    listing.add_argument("--root", type=Path, required=True)
    listing.set_defaults(func=cmd_list)
    return parser


def main() -> None:
    args = build_parser().parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
