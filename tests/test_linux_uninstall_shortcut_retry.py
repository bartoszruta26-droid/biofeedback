"""Retry local uninstall after a directory obstructs the desktop shortcut."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallShortcutRetryTest(unittest.TestCase):
    def test_retry_after_moving_obstruction_keeps_all_unrelated_files(self):
        with tempfile.TemporaryDirectory() as work:
            home = Path(work).resolve()
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            neighbor = shortcut.with_name("unrelated.desktop")
            data = home / ".local/share/biofeedback/data/probe"
            for directory in (install, shortcut, data.parent):
                directory.mkdir(parents=True)
            (install / "fixture").write_bytes(b"synthetic executable")
            (shortcut / "probe").write_bytes(b"synthetic obstruction")
            neighbor.write_bytes(b"unrelated shortcut")
            data.write_bytes(b"synthetic data")
            env = {"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C"}

            def run():
                return subprocess.run(
                    ["bash", str(SCRIPT)], cwd=home, env=env, input="",
                    capture_output=True, encoding="utf-8", timeout=5,
                )

            failed = run()
            self.assertNotEqual(failed.returncode, 0)
            self.assertIn("nie udało się usunąć skrótu Biofeedback", failed.stderr)
            self.assertNotIn("Usunięto", failed.stdout)
            self.assertFalse(install.exists())
            self.assertEqual((shortcut / "probe").read_bytes(), b"synthetic obstruction")
            self.assertEqual(data.read_bytes(), b"synthetic data")

            moved = shortcut.with_name("obstruction-preserved")
            shortcut.rename(moved)
            retried = run()
            self.assertEqual(retried.returncode, 0, retried.stderr)
            self.assertEqual(retried.stderr, "")
            self.assertIn("pozostawiono bez zmian", retried.stdout)
            self.assertFalse(shortcut.exists())
            self.assertFalse(install.exists())
            self.assertEqual((moved / "probe").read_bytes(), b"synthetic obstruction")
            self.assertEqual(neighbor.read_bytes(), b"unrelated shortcut")
            self.assertEqual(data.read_bytes(), b"synthetic data")
