#!/usr/bin/env python3
"""Create a clean Yumnei root filesystem staging tree."""
from __future__ import annotations
import argparse
import json
from pathlib import Path

DIRECTORIES = (
    "boot", "dev", "etc", "exf", "home/root", "proc", "sys", "tmp",
    "var/cache/ypt", "var/lib/ypt", "var/log", "ess/bin", "ess/include",
    "ess/lib", "ess/share", "ess/share/man", "ess/src",
)

def main() -> None:
    parser = argparse.ArgumentParser(description="Create a Yumnei root filesystem skeleton")
    parser.add_argument("destination", type=Path)
    parser.add_argument("--force", action="store_true")
    args = parser.parse_args()
    root = args.destination.resolve()
    if root.exists() and any(root.iterdir()) and not args.force:
        parser.error(f"{root} is not empty (pass --force to add the Yumnei layout)")
    root.mkdir(parents=True, exist_ok=True)
    for item in DIRECTORIES:
        (root / item).mkdir(parents=True, exist_ok=True)
    (root / "etc/os-release").write_text(
        "NAME=Yumnei\nPRETTY_NAME=\"Yumnei V2.1\"\nID=yumnei\n"
        "VERSION_ID=2.1\nDISTRIBUTOR=\"YNU Systems\"\n",
        encoding="utf-8",
    )
    (root / "etc/yumnei.conf").write_text(
        "# Yumnei system configuration\n"
        "SYSTEM_NAME=Yumnei\n"
        "PACKAGE_DATABASE=/var/lib/ypt/installed.json\n"
        "EXECUTABLE_DIRECTORY=/exf\n"
        "USERLAND_DIRECTORY=/ess\n",
        encoding="utf-8",
    )
    db = {"format": "yumnei-ypt-db", "version": 1, "packages": {}}
    (root / "var/lib/ypt/installed.json").write_text(
        json.dumps(db, indent=2) + "\n", encoding="utf-8"
    )
    (root / "home/root/.profile").write_text(
        "# Yumnei root profile\n"
        "export PATH=/exf:/ess/bin\n"
        "# Yumnei shell expands the token -| to the current user's home.\n",
        encoding="utf-8",
    )
    print(f"created Yumnei root filesystem at {root}")
    print("layout: /exf (executables), /ess (userland), /home, /etc, /var, /dev, /proc, /sys")

if __name__ == "__main__":
    main()
