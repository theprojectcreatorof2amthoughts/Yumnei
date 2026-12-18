import importlib.util
import io
import json
import struct
import tarfile
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "tools" / "ypkg.py"
SPEC = importlib.util.spec_from_file_location("ypkg", TOOL)
ypkg = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(ypkg)


def make_yex(path):
    header = struct.pack(
        "<4sHHHHQQQQQQII12s",
        b"YEX1", 1, 80, 1, 0,
        81, 80, 1, 81, 0, 0,
        0, 65536, b"\0" * 12,
    )
    path.write_bytes(header + b"\xc3")


class YPKGBuilderTests(unittest.TestCase):
    def test_builds_expected_archive_tree_and_manifest(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            build = root / "build"
            (build / "include").mkdir(parents=True)
            make_yex(build / "gyy.yex")
            (build / "ytdio.hly").write_text("#pragma once\n")
            config = root / "ypkgconf.ypcf"
            config.write_text(
                '$pkgname "gyy"\n'
                '$version "1.0.0"\n'
                '$arch "x86_64"\n'
                '$usedir "build" #dir#\n'
                '$outpt "pkgbld" #otp#\n'
                '!cnvrt _EXEC_ -> .yex\n'
                '!pkgup *.yex => "*otp*/GYY.ypkg"\n'
                '!pkgup *.hly => "*otp*/GYY.ypkg"\n',
                encoding="utf-8",
            )
            output = ypkg.build(config)
            self.assertTrue(output.is_file())
            raw = output.read_bytes()
            magic, version, flags, msize, psize, digest = ypkg.HEADER.unpack_from(raw)
            self.assertEqual((magic, version, flags, msize), (b"YPKG", 1, 0, 0))
            payload = raw[ypkg.HEADER.size:]
            import hashlib
            self.assertEqual(hashlib.sha256(payload).digest(), digest)
            with tarfile.open(fileobj=io.BytesIO(payload), mode="r:gz") as archive:
                names = set(archive.getnames())
                self.assertEqual(names, {"ypkgmft.ymft", "exp/gyy.yex", "ext/yinclude/ytdio.hly"})
                manifest = json.loads(archive.extractfile("ypkgmft.ymft").read())
            self.assertEqual(manifest["name"], "gyy")
            self.assertEqual(manifest["architecture"], "x86_64")
            self.assertEqual(
                {x["install_path"] for x in manifest["files"]},
                {"exf/gyy.yex", "ess/yinclude/ytdio.hly"},
            )

    def test_rejects_host_executable_disguised_as_yex(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            build = root / "build"
            build.mkdir()
            (build / "program.yex").write_bytes(b"MZnot-yex")
            config = root / "ypkgconf.ypcf"
            config.write_text(
                '$pkgname "bad"\n$usedir "build"\n$outpt "pkgbld"\n'
                '!pkgup *.yex => "pkgbld/bad.ypkg"\n',
                encoding="utf-8",
            )
            with self.assertRaises(ypkg.PackageError):
                ypkg.build(config)

    def test_rejects_unsupported_architecture(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            config = root / "ypkgconf.ypcf"
            config.write_text('$pkgname "bad"\n$arch "arm64"\n')
            with self.assertRaises(ypkg.PackageError):
                ypkg.parse_config(config)


    def test_conditional_else_does_not_run_error_branch_when_directory_exists(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "build").mkdir()
            config = root / "ypkgconf.ypcf"
            config.write_text(
                '$pkgname "conditional"\\n'
                '$usedir "build" #dir#\\n'
                '$outpt "pkgbld" #otp#\\n'
                '!if dir == 0 {\\n'
                '    printf("missing build directory")\\n'
                '    !errcd 1\\n'
                '}\\n'
                '!else {\\n'
                '    !cont\\n'
                '}\\n',
                encoding="utf-8",
            )
            parsed = ypkg.parse_config(config)
            self.assertEqual(parsed["usedir"], "build")

    def test_directory_qualified_pkgup_rules_collect_from_project_root(self):
        with tempfile.TemporaryDirectory() as td:
            root = Path(td)
            (root / "build").mkdir()
            (root / "yinclude").mkdir()
            (root / "ylib").mkdir()
            make_yex(root / "build" / "tool.yex")
            (root / "yinclude" / "api.hly").write_text("header\\n")
            (root / "ylib" / "libtool.a").write_bytes(b"archive")
            config = root / "ypkgconf.ypcf"
            config.write_text(
                '$pkgname "multi-source"\\n'
                '$version "1.0"\\n'
                '$arch "x86_64"\\n'
                '$usedir "build" #dir#\\n'
                '$outpt "pkgbld" #otp#\\n'
                '!if dir == 0 {\\n'
                '    !errcd 1\\n'
                '}\\n'
                '!else {\\n'
                '    !cont\\n'
                '}\\n'
                '!pkgup *.yex => "*otp*/multi.ypkg"\\n'
                '!pkgup yinclude/*.hly => "*otp*/multi.ypkg"\\n'
                '!pkgup ylib/*.a => "*otp*/multi.ypkg"\\n',
                encoding="utf-8",
            )
            output = ypkg.build(config)
            with tarfile.open(fileobj=io.BytesIO(output.read_bytes()[ypkg.HEADER.size:]), mode="r:gz") as archive:
                self.assertEqual(
                    set(archive.getnames()),
                    {"ypkgmft.ymft", "exp/tool.yex", "ext/yinclude/api.hly", "ext/ylib/libtool.a"},
                )


if __name__ == "__main__":
    unittest.main()
