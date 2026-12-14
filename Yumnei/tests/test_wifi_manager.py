import json
import os
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

TOOL = Path(__file__).resolve().parents[1] / "tools" / "wifi-manager.py"


class WifiProfileTests(unittest.TestCase):
    def run_tool(self, *args, input_text=None):
        return subprocess.run(
            [sys.executable, str(TOOL), *map(str, args)],
            input=input_text, text=True, capture_output=True,
        )

    def test_profile_storage_permissions_and_secret_redaction(self):
        with tempfile.TemporaryDirectory() as temporary:
            database = Path(temporary) / "wifi-profiles.json"
            result = self.run_tool("--database", database, "add", "Test Network",
                                   input_text="correct-horse-battery\n")
            self.assertEqual(result.returncode, 0, result.stderr)
            data = json.loads(database.read_text(encoding="utf-8"))
            self.assertEqual(data["profiles"][0]["credential"], "correct-horse-battery")
            if os.name == "posix":
                self.assertEqual(database.stat().st_mode & 0o777, 0o600)
            listing = self.run_tool("--database", database, "list")
            self.assertIn("Test Network", listing.stdout)
            self.assertNotIn("correct-horse-battery", listing.stdout)
            removed = self.run_tool("--database", database, "remove", "Test Network")
            self.assertEqual(removed.returncode, 0, removed.stderr)
            self.assertEqual(json.loads(database.read_text())["profiles"], [])


if __name__ == "__main__":
    unittest.main()
