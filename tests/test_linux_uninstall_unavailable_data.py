"""Uninstall reports an unavailable data directory without prompting."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UnavailableData(unittest.TestCase):
    def test_missing_or_non_directory_data_is_reported_without_confirmation(self):
        for available_file in (False, True):
            with self.subTest(regular_file=available_file), tempfile.TemporaryDirectory() as tmp:
                home = Path(tmp)
                install = home / ".local/opt/biofeedback"
                install.mkdir(parents=True)
                (install / "fixture-app").write_bytes(b"test only")
                desktop = home / ".local/share/applications/biofeedback.desktop"
                desktop.parent.mkdir(parents=True)
                desktop.write_bytes(b"test shortcut")
                data = home / ".local/share/biofeedback/data"
                data.parent.mkdir()
                sibling = data.parent / "neighbor-fixture"
                sibling.write_bytes(b"untouched")
                if available_file:
                    data.write_bytes(b"not a directory")
                env = {"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C",
                       "BIOFEEDBACK_REMOVE_DATA": "1"}
                result = subprocess.run(
                    ["bash", str(SCRIPT)], env=env, cwd=home, input=b"",
                    capture_output=True, timeout=10, check=False,
                )
                self.assertEqual(result.returncode, 1)
                self.assertEqual(result.stdout, b"")
                self.assertIn("katalog danych nie istnieje".encode(), result.stderr)
                self.assertFalse(install.exists())
                self.assertFalse(desktop.exists())
                self.assertEqual(sibling.read_bytes(), b"untouched")
                if available_file:
                    self.assertEqual(data.read_bytes(), b"not a directory")
                else:
                    self.assertFalse(data.exists())
