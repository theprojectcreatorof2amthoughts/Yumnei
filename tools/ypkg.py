#!/usr/bin/env python3
"""Build and inspect Yumnei .ypkg package archives (format version 1)."""
import argparse
import hashlib
import io
import json
import pathlib
import stat
import struct
import sys
import tarfile

MAGIC = b"YUMPKG1\0"
HEADER = struct.Struct("<8sIQ")
MAX_MANIFEST = 4 * 1024 * 1024
MAX_PAYLOAD = 2 * 1024 * 1024 * 1024
MAX_FILE = 1024 * 1024 * 1024


class PackageError(Exception):
    pass


def canonical_json(value):
    return json.dumps(value, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")


def safe_relative(name):
    path = pathlib.PurePosixPath(name)
    if not name or path.is_absolute() or any(part in ("", ".", "..") for part in path.parts):
        raise PackageError("unsafe package path: " + repr(name))
    if "\\" in name or "\0" in name:
        raise PackageError("invalid package path: " + repr(name))
    return path


def read_package(filename):
    with open(filename, "rb") as stream:
        header = stream.read(HEADER.size)
        if len(header) != HEADER.size:
            raise PackageError("truncated package header")
        magic, manifest_size, payload_size = HEADER.unpack(header)
        if magic != MAGIC:
            raise PackageError("not a Yumnei .ypkg v1 package")
        if manifest_size == 0 or manifest_size > MAX_MANIFEST or payload_size > MAX_PAYLOAD:
            raise PackageError("package section size is outside supported limits")
        manifest_bytes = stream.read(manifest_size)
        payload = stream.read(payload_size)
        if len(manifest_bytes) != manifest_size or len(payload) != payload_size:
            raise PackageError("truncated package contents")
        if stream.read(1):
            raise PackageError("unexpected trailing data after package payload")
    try:
        manifest = json.loads(manifest_bytes.decode("utf-8"))
    except (UnicodeDecodeError, json.JSONDecodeError) as error:
        raise PackageError("invalid package manifest: " + str(error)) from error
    if not isinstance(manifest, dict) or manifest.get("format") != 1:
        raise PackageError("unsupported package manifest format")
    return manifest, payload


def validate_manifest(manifest):
    for field in ("name", "version", "arch", "description"):
        if not isinstance(manifest.get(field), str) or not manifest[field].strip():
            raise PackageError("manifest field is missing or invalid: " + field)
    if not isinstance(manifest.get("depends"), list) or not all(isinstance(x, str) for x in manifest["depends"]):
        raise PackageError("manifest depends must be a list of strings")
    files = manifest.get("files")
    if not isinstance(files, list):
        raise PackageError("manifest files must be a list")
    seen = set()
    for item in files:
        if not isinstance(item, dict):
            raise PackageError("invalid file record")
        path = safe_relative(item.get("path", ""))
        name = str(path)
        if name in seen:
            raise PackageError("duplicate file path: " + name)
        seen.add(name)
        if len(name.encode("utf-8")) > 100:
            raise PackageError("package paths longer than 100 UTF-8 bytes are not supported: " + name)
        if not isinstance(item.get("size"), int) or item["size"] < 0 or item["size"] > MAX_FILE:
            raise PackageError("invalid or oversized file: " + name)
        if not isinstance(item.get("sha256"), str) or len(item["sha256"]) != 64:
            raise PackageError("invalid SHA-256 for " + name)
        if not isinstance(item.get("mode"), int) or item["mode"] < 0 or item["mode"] > 0o777:
            raise PackageError("invalid file mode for " + name)


def pack(args):
    root = pathlib.Path(args.directory).resolve()
    if not root.is_dir():
        raise PackageError("package source is not a directory")
    records = []
    buffer = io.BytesIO()
    with tarfile.open(fileobj=buffer, mode="w:gz", format=tarfile.USTAR_FORMAT) as archive:
        for path in sorted(root.rglob("*")):
            if path.is_symlink():
                raise PackageError("symbolic links are not supported: " + str(path.relative_to(root)))
            if path.is_dir():
                continue
            if not path.is_file():
                raise PackageError("only regular files can be packaged: " + str(path.relative_to(root)))
            relative = path.relative_to(root).as_posix()
            safe_relative(relative)
            if len(relative.encode("utf-8")) > 100:
                raise PackageError("package paths longer than 100 UTF-8 bytes are not supported: " + relative)
            data = path.read_bytes()
            mode = stat.S_IMODE(path.stat().st_mode) & 0o777
            records.append({"path": relative, "size": len(data),
                            "sha256": hashlib.sha256(data).hexdigest(), "mode": mode})
            info = tarfile.TarInfo(relative)
            info.size = len(data)
            info.mode = mode
            info.uid = info.gid = 0
            info.uname = info.gname = ""
            info.mtime = 0
            archive.addfile(info, io.BytesIO(data))

    manifest = {"format": 1, "name": args.name, "version": args.version,
                "arch": args.arch, "description": args.description,
                "depends": args.depends or [], "files": records}
    validate_manifest(manifest)
    manifest_bytes = canonical_json(manifest)
    payload = buffer.getvalue()
    if len(manifest_bytes) > MAX_MANIFEST or len(payload) > MAX_PAYLOAD:
        raise PackageError("package exceeds supported size limits")
    output = pathlib.Path(args.output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with output.open("wb") as stream:
        stream.write(HEADER.pack(MAGIC, len(manifest_bytes), len(payload)))
        stream.write(manifest_bytes)
        stream.write(payload)
    print("Created", output, "with", len(records), "files")


def inspect(args):
    manifest, _ = read_package(args.package)
    validate_manifest(manifest)
    print("Yumnei package format:", manifest["format"])
    print("Name:", manifest["name"])
    print("Version:", manifest["version"])
    print("Architecture:", manifest["arch"])
    print("Description:", manifest["description"])
    print("Dependencies:", ", ".join(manifest["depends"]) or "(none)")
    print("Files:", len(manifest["files"]))
    for item in manifest["files"]:
        print("  {path} ({size} bytes)".format(**item))


def verified_members(manifest, payload):
    validate_manifest(manifest)
    expected = {item["path"]: item for item in manifest["files"]}
    found = set()
    try:
        archive = tarfile.open(fileobj=io.BytesIO(payload), mode="r:gz")
    except (tarfile.TarError, OSError) as error:
        raise PackageError("invalid compressed package payload: " + str(error)) from error

    with archive:
        for member in archive:
            name = str(safe_relative(member.name))
            if name not in expected or name in found:
                raise PackageError("unexpected or duplicate payload entry: " + name)
            if not member.isfile():
                raise PackageError("non-regular archive entry rejected: " + name)
            record = expected[name]
            if member.size != record["size"]:
                raise PackageError("file size mismatch: " + name)
            source = archive.extractfile(member)
            if source is None:
                raise PackageError("cannot read payload file: " + name)
            digest = hashlib.sha256()
            total = 0
            while True:
                chunk = source.read(1024 * 1024)
                if not chunk:
                    break
                total += len(chunk)
                digest.update(chunk)
            if total != record["size"] or digest.hexdigest() != record["sha256"]:
                raise PackageError("checksum mismatch: " + name)
            found.add(name)
    if found != set(expected):
        raise PackageError("payload is missing files: " + ", ".join(sorted(set(expected) - found)))
    return expected


def verify(args):
    manifest, payload = read_package(args.package)
    verified_members(manifest, payload)
    print("Package verified:", manifest["name"], manifest["version"], "(" + manifest["arch"] + ")")


def extract(args):
    manifest, payload = read_package(args.package)
    expected = verified_members(manifest, payload)
    destination = pathlib.Path(args.destination).resolve()
    if destination.exists() and (not destination.is_dir() or any(destination.iterdir())):
        raise PackageError("destination must be an empty directory: " + str(destination))
    destination.mkdir(parents=True, exist_ok=True)
    with tarfile.open(fileobj=io.BytesIO(payload), mode="r:gz") as archive:
        for member in archive:
            name = str(safe_relative(member.name))
            target = (destination / pathlib.PurePosixPath(name)).resolve()
            if destination != target and destination not in target.parents:
                raise PackageError("extraction path escapes destination")
            target.parent.mkdir(parents=True, exist_ok=True)
            source = archive.extractfile(member)
            if source is None:
                raise PackageError("cannot read payload file: " + name)
            with target.open("xb") as output:
                while True:
                    chunk = source.read(1024 * 1024)
                    if not chunk:
                        break
                    output.write(chunk)
            target.chmod(expected[name]["mode"])
    print("Extracted", len(expected), "verified files to", destination)


def main():
    parser = argparse.ArgumentParser(description="Yumnei package archive utility")
    commands = parser.add_subparsers(dest="command", required=True)
    command = commands.add_parser("pack", help="create a .ypkg archive")
    command.add_argument("directory")
    command.add_argument("output")
    command.add_argument("--name", required=True)
    command.add_argument("--version", required=True)
    command.add_argument("--arch", default="any")
    command.add_argument("--description", default="")
    command.add_argument("--depends", action="append", default=[])
    command.set_defaults(function=pack)
    for name, function, help_text in (
        ("inspect", inspect, "display package metadata"),
        ("verify", verify, "validate package contents and checksums"),
    ):
        command = commands.add_parser(name, help=help_text)
        command.add_argument("package")
        command.set_defaults(function=function)
    command = commands.add_parser("extract", help="verify and extract package files")
    command.add_argument("package")
    command.add_argument("destination")
    command.set_defaults(function=extract)
    args = parser.parse_args()
    try:
        args.function(args)
    except (PackageError, OSError, ValueError, tarfile.TarError) as error:
        print("ypkg:", error, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
