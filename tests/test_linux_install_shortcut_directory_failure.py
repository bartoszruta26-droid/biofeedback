#!/usr/bin/env python3
"""Check that a blocked shortcut directory stops before copying the bundle."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]


class ShortcutDirectoryFailure(unittest.TestCase):
    def test_existing_copy_is_not_replaced_until_shortcut_directory_is_ready(self):
        with TemporaryDirectory() as work:
            root = Path(work)
            source = root / "synthetic-bundle"
            source.mkdir()
            for filename in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
                shutil.copyfile(ROOT / "packaging/linux" / filename, source / filename)
            (source / "biofeedback").write_bytes(b"synthetic new bundle")
            home = root / "home"
            install = home / ".local/opt/biofeedback"
            install.mkdir(parents=True)
            existing = install / "biofeedback"
            existing.write_bytes(b"synthetic previous bundle")
            blocker = home / ".local/share/applications"
            blocker.parent.mkdir(parents=True)
            blocker.write_bytes(b"synthetic file in place of shortcut directory")
            independent = blocker.parent / "unrelated.txt"
            independent.write_bytes(b"untouched")

            tools = root / "tools"
            tools.mkdir()
            identity = tools / "id"
            identity.write_text("#!/bin/sh\nprintf '%s\\n' dialout\n", encoding="utf-8")
            identity.chmod(0o700)

            def run():
                return subprocess.run(
                    ["bash", str(source / "install.sh")], cwd=root,
                    env={"HOME": str(home), "PATH": f"{tools}:/usr/bin:/bin",
                         "LC_ALL": "C", "USER": "fixture"},
                    capture_output=True, timeout=10,
                )

            failed = run()
            self.assertNotEqual(failed.returncode, 0)
            self.assertIn(b"applications", failed.stderr)
            self.assertNotIn(b"Zainstalowano Biofeedback", failed.stdout)
            self.assertEqual(existing.read_bytes(), b"synthetic previous bundle")
            self.assertEqual(blocker.read_bytes(), b"synthetic file in place of shortcut directory")
            self.assertEqual(independent.read_bytes(), b"untouched")

            # A second invocation is explicitly requested only after removing the fixture blocker.
            blocker.unlink()
            restored = run()
            self.assertEqual(restored.returncode, 0, restored.stderr)
            self.assertEqual(existing.read_bytes(), b"synthetic new bundle")
            self.assertTrue((blocker / "biofeedback.desktop").is_file())
            self.assertEqual(independent.read_bytes(), b"untouched")


if __name__ == "__main__":
    unittest.main()
