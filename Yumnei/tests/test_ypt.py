import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1] / "tools"
YPT = TOOLS / "ypt.py"
YPKG = TOOLS / "ypkg.py"
MKROOTFS = TOOLS / "mkrootfs.py"


class YumneiPackageManagerTests(unittest.TestCase):
    def run_tool(self, script, *args, ok=True):
        result = subprocess.run(
            [sys.executable, str(script), *map(str, args)],
            text=True, capture_output=True,
        )
        if ok and result.returncode:
            self.fail(result.stdout + result.stderr)
        if not ok and result.returncode == 0:
            self.fail("command unexpectedly succeeded")
        return result

    def test_package_lifecycle_and_rootfs_layout(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            root = temp / "rootfs"
            package_dir = temp / "hello"
            (package_dir / "exf").mkdir(parents=True)
            (package_dir / "ess/share/doc/hello").mkdir(parents=True)
            (package_dir / "exf/hello").write_text("#!/bin/sh\necho hello\n")
            (package_dir / "ess/share/doc/hello/README").write_text("hello package\n")
            (package_dir / "package.json").write_text(json.dumps({
                "name": "hello", "version": "1.0", "architecture": "x86_64",
                "files": ["exf/hello", "ess/share/doc/hello/README"],
            }))
            archive = temp / "hello.ypkg"
            self.run_tool(MKROOTFS, root)
            self.run_tool(YPT, "pack", package_dir, "-o", archive)
            self.run_tool(YPT, "verify", archive)
            self.run_tool(YPT, "ins", archive, "--root", root)
            self.assertTrue((root / "exf/hello").is_file())
            listing = self.run_tool(YPT, "list", "--root", root)
            self.assertIn("hello 1.0", listing.stdout)
            self.run_tool(YPT, "remove", "hello", "--root", root)
            self.assertFalse((root / "exf/hello").exists())
            self.assertFalse((root / "ess/share/doc/hello/README").exists())

    def test_rejects_parent_traversal_in_manifest(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            package_dir = temp / "bad"
            package_dir.mkdir()
            (package_dir / "package.json").write_text(json.dumps({
                "name": "bad", "version": "1", "files": ["../outside"],
            }))
            result = self.run_tool(YPT, "pack", package_dir, "-o", temp / "bad.ypkg", ok=False)
            self.assertIn("unsafe package path", result.stderr)

    def test_refuses_overwriting_unowned_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            root = temp / "root"
            package_dir = temp / "pkg"
            (package_dir / "exf").mkdir(parents=True)
            (package_dir / "exf/tool").write_text("new")
            (package_dir / "package.json").write_text(json.dumps({
                "name": "tool", "version": "1", "files": ["exf/tool"],
            }))
            archive = temp / "tool.ypkg"
            self.run_tool(MKROOTFS, root)
            (root / "exf").mkdir(exist_ok=True)
            (root / "exf/tool").write_text("existing")
            self.run_tool(YPT, "pack", package_dir, "-o", archive)
            result = self.run_tool(YPT, "ins", archive, "--root", root, ok=False)
            self.assertIn("refusing to overwrite", result.stderr)
            self.assertEqual((root / "exf/tool").read_text(), "existing")

    def test_refuses_symlinked_parent_directory(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            root = temp / "root"
            outside = temp / "outside"
            outside.mkdir()
            package_dir = temp / "pkg"
            (package_dir / "exf").mkdir(parents=True)
            (package_dir / "exf/escape").write_text("must not escape")
            (package_dir / "package.json").write_text(json.dumps({
                "name": "escape", "version": "1", "files": ["exf/escape"],
            }))
            archive = temp / "escape.ypkg"
            self.run_tool(MKROOTFS, root)
            (root / "exf").rmdir()
            (root / "exf").symlink_to(outside, target_is_directory=True)
            self.run_tool(YPT, "pack", package_dir, "-o", archive)
            result = self.run_tool(YPT, "ins", archive, "--root", root, ok=False)
            self.assertIn("refusing symlink", result.stderr)
            self.assertFalse((outside / "escape").exists())


    def test_rejects_unsupported_architecture(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            package_dir = temp / "bad-arch"
            (package_dir / "exf").mkdir(parents=True)
            (package_dir / "exf/tool").write_text("tool")
            (package_dir / "package.json").write_text(json.dumps({
                "name": "bad-arch", "version": "1", "architecture": "arm64",
                "files": ["exf/tool"],
            }))
            result = self.run_tool(YPT, "pack", package_dir, "-o",
                                   temp / "bad.ypkg", ok=False)
            self.assertIn("unsupported package architecture", result.stderr)

    def test_rejects_duplicate_package_paths(self):
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            package_dir = temp / "duplicate"
            (package_dir / "exf").mkdir(parents=True)
            (package_dir / "exf/tool").write_text("tool")
            (package_dir / "package.json").write_text(json.dumps({
                "name": "duplicate", "version": "1",
                "files": ["exf/tool", "exf/tool"],
            }))
            result = self.run_tool(YPT, "pack", package_dir, "-o",
                                   temp / "duplicate.ypkg", ok=False)
            self.assertIn("duplicate package path", result.stderr)

    def test_installs_ypkgconf_generated_package_layout(self):
        import struct
        with tempfile.TemporaryDirectory() as temporary:
            temp = Path(temporary)
            build = temp / "build"
            build.mkdir()
            # Minimal structurally valid YEX v1 fixture (one-byte code section).
            header = struct.pack(
                "<4sHHHHQQQQQQII12s",
                b"YEX1", 1, 80, 1, 0, 81, 80, 1, 81, 0, 0,
                0, 65536, b"\\0" * 12,
            )
            (build / "hello.yex").write_bytes(header + b"\\xc3")
            config = temp / "ypkgconf.ypcf"
            config.write_text(
                '$pkgname "hello-yex"\\n$version "1.0"\\n$arch "x86_64"\\n'
                '$usedir "build" #dir#\\n$outpt "pkgbld" #otp#\\n'
                '!pkgup *.yex => "*otp*/hello.ypkg"\\n',
                encoding="utf-8",
            )
            self.run_tool(YPKG, "build", config)
            archive = temp / "pkgbld" / "hello.ypkg"
            root = temp / "root"
            self.run_tool(MKROOTFS, root)
            self.run_tool(YPT, "verify", archive)
            self.run_tool(YPT, "ins", archive, "--root", root)
            self.assertEqual((root / "exf/hello.yex").read_bytes(), header + b"\\xc3")


if __name__ == "__main__":
    unittest.main()
