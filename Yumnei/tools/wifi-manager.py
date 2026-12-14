#!/usr/bin/env python3
"""Manage Yumnei Wi-Fi connection profiles for future native wifi-manager."""
from __future__ import annotations

import argparse
import getpass
import json
import os
from pathlib import Path
import tempfile

DEFAULT_DB = Path("etc/yumnei/wifi-profiles.json")


def fail(message: str) -> None:
    raise SystemExit("wifi-manager: error: " + message)


def load(path: Path) -> dict:
    if not path.exists():
        return {"format": "yumnei-wifi-profiles", "version": 1, "profiles": []}
    try:
        data = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, json.JSONDecodeError) as exc:
        fail(f"cannot read profile database: {exc}")
    if data.get("format") != "yumnei-wifi-profiles" or data.get("version") != 1:
        fail("unsupported Wi-Fi profile database")
    if not isinstance(data.get("profiles"), list):
        fail("invalid profiles list")
    return data


def save(path: Path, data: dict) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, temporary = tempfile.mkstemp(prefix="wifi-profiles.", dir=path.parent)
    try:
        os.fchmod(fd, 0o600)
        with os.fdopen(fd, "w", encoding="utf-8") as stream:
            json.dump(data, stream, indent=2, sort_keys=True)
            stream.write("\n")
            stream.flush()
            os.fsync(stream.fileno())
        os.replace(temporary, path)
        os.chmod(path, 0o600)
    finally:
        if os.path.exists(temporary):
            os.unlink(temporary)


def add(args):
    path = args.database
    ssid = args.ssid
    if not 1 <= len(ssid.encode("utf-8")) <= 32:
        fail("SSID must be 1 to 32 UTF-8 bytes")
    password = getpass.getpass("Wi-Fi passphrase (input hidden): ")
    if not (8 <= len(password) <= 63 or (len(password) == 64 and all(c in "0123456789abcdefABCDEF" for c in password))):
        fail("WPA2/WPA3 personal passphrase must be 8-63 characters or a 64-digit PSK")
    data = load(path)
    data["profiles"] = [p for p in data["profiles"] if p.get("ssid") != ssid]
    data["profiles"].append({"ssid": ssid, "security": "wpa-personal", "credential": password})
    save(path, data)
    print(f"saved profile for {ssid!r} in {path} (mode 0600)")


def listing(args):
    data = load(args.database)
    for item in data["profiles"]:
        print(f'{item["ssid"]} [{item.get("security", "unknown")}]')


def remove(args):
    data = load(args.database)
    before = len(data["profiles"])
    data["profiles"] = [p for p in data["profiles"] if p.get("ssid") != args.ssid]
    if len(data["profiles"]) == before:
        fail(f"profile not found: {args.ssid}")
    save(args.database, data)
    print(f"removed profile {args.ssid!r}")


def main():
    parser = argparse.ArgumentParser(prog="wifi-manager", description="Yumnei Wi-Fi profile store")
    parser.add_argument("--database", type=Path, default=DEFAULT_DB)
    sub = parser.add_subparsers(dest="command", required=True)
    a = sub.add_parser("add"); a.add_argument("ssid"); a.set_defaults(func=add)
    l = sub.add_parser("list"); l.set_defaults(func=listing)
    r = sub.add_parser("remove"); r.add_argument("ssid"); r.set_defaults(func=remove)
    args = parser.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
