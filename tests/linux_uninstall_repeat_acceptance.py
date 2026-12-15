"""Retry ordinary uninstall without recreating files or removing existing data."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallRepeatTest(unittest.TestCase):
    def test_repeat_after_standard_or_cancelled_uninstall(self):
        for initial_mode in ("0", "1"):
            with self.subTest(initial_mode=initial_mode), tempfile.TemporaryDirectory() as work:
                home = Path(work).resolve()
                install = home / ".local/opt/biofeedback"
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                data = home / ".local/share/biofeedback/data"
                for directory in (install, shortcut.parent, data):
                    directory.mkdir(parents=True)
                marker = data / "synthetic.bin"
                marker.write_bytes(b"fixture\n\0tail")
                shortcut.write_text("fixture shortcut\n", encoding="utf-8")

                def run(mode, answer=""):
                    env = {"PATH": os.defpath, "HOME": str(home),
                           "BIOFEEDBACK_REMOVE_DATA": mode}
                    return subprocess.run(["bash", SCRIPT], cwd=home, env=env,
                                          input=answer, text=True, encoding="utf-8",
                                          capture_output=True, timeout=10)

                first = run(initial_mode, "ANULUJ\n")
                self.assertEqual(first.returncode, 1 if initial_mode == "1" else 0,
                                 first.stderr)
                for attempt in range(2):
                    with self.subTest(retry=attempt):
                        later = run("0")
                        self.assertEqual(later.returncode, 0, later.stderr)
                        self.assertIn("pozostawiono bez zmian", later.stdout)
                        self.assertFalse(install.exists())
                        self.assertFalse(shortcut.exists())
                        self.assertEqual(marker.read_bytes(), b"fixture\n\0tail")
