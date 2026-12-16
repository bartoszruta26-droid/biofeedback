"""An incomplete local fixture bundle must not modify an existing installation."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class IncompleteBundle(unittest.TestCase):
    def test_each_required_file_is_checked_before_installing(self):
        inputs = ("biofeedback", "run.sh", "uninstall.sh", "biofeedback.desktop.in")
        for missing in inputs:
            with self.subTest(missing=missing), tempfile.TemporaryDirectory() as directory:
                root = Path(directory)
                bundle, home = root / "bundle", root / "home"
                bundle.mkdir()
                shutil.copyfile(SCRIPT, bundle / "install.sh")
                install = home / ".local/opt/biofeedback"
                install.mkdir(parents=True)
                kept = install / "biofeedback"
                kept.write_bytes(b"old fixture")
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                shortcut.parent.mkdir(parents=True)
                shortcut.write_bytes(b"old shortcut")
                for name in inputs:
                    if name != missing:
                        (bundle / name).write_bytes(b"new fixture")
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh")], cwd=root,
                    env={"PATH": os.defpath, "HOME": str(home), "LC_ALL": "C"},
                    capture_output=True, timeout=10, check=False,
                )
                self.assertEqual(result.returncode, 1)
                self.assertIn(missing.encode(), result.stderr)
                self.assertIn("Niekompletny pakiet".encode(), result.stderr)
                self.assertEqual(result.stdout, b"")
                self.assertEqual(kept.read_bytes(), b"old fixture")
                self.assertEqual(shortcut.read_bytes(), b"old shortcut")
                self.assertEqual(list(install.iterdir()), [kept])
