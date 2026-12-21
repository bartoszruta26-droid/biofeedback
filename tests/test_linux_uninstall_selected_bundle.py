"""Uninstalling a selected local bundle leaves its sibling and data alone."""

import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class SideBySideBundleTest(unittest.TestCase):
    def test_only_selected_bundle_is_removed_from_fake_home(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-bundle-scope-") as work:
            home = Path(work)
            install_root = home / ".local/opt/biofeedback"
            selected = install_root / "stara próba"
            sibling = install_root / "aktualna próba"
            data = home / ".local/share/biofeedback/data"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            fixtures = {
                selected / "fixture-program": b"old fake bundle",
                sibling / "fixture-program": b"other fake bundle",
                data / "note.txt": b"fake local text",
                shortcut: b"fake menu entry",
            }
            for path, content in fixtures.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(content)
            snapshot = {p: p.stat().st_ino for p in (sibling / "fixture-program", data / "note.txt")}
            result = subprocess.run(
                ["bash", str(SCRIPT)], cwd=home, input="", text=True, capture_output=True,
                env={"PATH": os.defpath, "HOME": str(home), "BIOFEEDBACK_INSTALL_DIR": str(selected)},
                timeout=5,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(selected.exists())
            self.assertFalse(shortcut.exists())
            self.assertTrue(install_root.is_dir())
            for path, inode in snapshot.items():
                self.assertEqual(path.read_bytes(), fixtures[path])
                self.assertEqual(path.stat().st_ino, inode)
            self.assertIn("Dane pacjentów pozostawiono bez zmian.", result.stdout)


if __name__ == "__main__":
    unittest.main()
