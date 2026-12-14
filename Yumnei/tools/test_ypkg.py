#!/usr/bin/env python3
"""Integration tests for the Yumnei YPKG reference tool."""
import json
from pathlib import Path
import subprocess
import sys
import tempfile

TOOL = Path(__file__).with_name("ypkg.py")


def run(*args, ok=True):
    result = subprocess.run(
        [sys.executable, str(TOOL), *map(str, args)],
        text=True, capture_output=True,
    )
    if ok and result.returncode != 0:
        raise AssertionError(result.stdout + result.stderr)
    if not ok and result.returncode == 0:
        raise AssertionError("command unexpectedly succeeded")
    return result


def main():
    with tempfile.TemporaryDirectory(prefix="yumnei-ypkg-test-") as temp:
        root = Path(temp)
        source = root / "source"
        source.mkdir()
        (source / "bin").mkdir()
        (source / "yumnei-package.json").write_text(json.dumps({
            "name": "test-app",
            "version": "1.2.3",
            "architecture": "x86_64",
            "description": "YPKG integration fixture",
            "dependencies": [],
        }), encoding="utf-8")
        (source / "bin" / "hello.yex").write_bytes(b"YEX test payload\x00\x01")
        package = root / "test-app.ypkg"
        run("pack", source, "-o", package)
        run("verify", package)
        inspected = run("inspect", package)
        assert "test-app 1.2.3" in inspected.stdout
        destination = root / "installed"
        run("extract", package, "-C", destination)
        assert (destination / "bin" / "hello.yex").read_bytes() == b"YEX test payload\x00\x01"

        damaged = root / "damaged.ypkg"
        contents = bytearray(package.read_bytes())
        contents[-1] ^= 0x01
        damaged.write_bytes(contents)
        run("verify", damaged, ok=False)

    print("YPKG integration tests passed.")


if __name__ == "__main__":
    main()
