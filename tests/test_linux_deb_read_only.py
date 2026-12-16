"""Confirm that the desktop DEB check only reads a disposable package."""
import hashlib
import os
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")


@unittest.skipUnless(which("dpkg-deb"), "requires dpkg-deb")
class DebianReadOnlyTests(unittest.TestCase):
    def test_repeat_check_leaves_archive_and_fixture_directories_unchanged(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-readonly-") as work:
            root = Path(work)
            stage, home, cwd = [root / name for name in ("staging", "fictional-home", "reader-cwd")]
            for path in (stage, home, cwd):
                path.mkdir()
            for name, contents in {
                "DEBIAN/control": (
                    "Package: biofeedback-fixture\nVersion: 1\nArchitecture: amd64\n"
                    "Maintainer: Fixture <fixture@example.test>\nDescription: Fixture only\n"
                ),
                BINARY: "Inert fixture, not a program.\n",
                DESKTOP: "[Desktop Entry]\nType=Application\nName=Fixture\n"
                         "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n",
                ICON: "<svg/>\n",
            }.items():
                file = stage / name
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(contents, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            deb = root / "fictional-package.deb"
            subprocess.run(
                ["dpkg-deb", "--build", "--root-owner-group", stage, deb],
                check=True, capture_output=True, timeout=30,
            )
            deb.chmod(0o444)
            original = hashlib.sha256(deb.read_bytes()).digest()
            stat = deb.stat()
            env = {**os.environ, "HOME": str(home), "LC_ALL": "C"}
            reports = []
            for _ in range(2):
                process = subprocess.run(
                    [sys.executable, CHECKER, deb, "--arch", "amd64"],
                    cwd=cwd, env=env, capture_output=True, text=True, timeout=30,
                )
                self.assertEqual(process.returncode, 0, process.stderr)
                self.assertIn("not installed or run", process.stdout)
                self.assertFalse(process.stderr)
                reports.append(process.stdout)
                self.assertEqual(hashlib.sha256(deb.read_bytes()).digest(), original)
                self.assertEqual(deb.stat().st_mode, stat.st_mode)
                self.assertEqual(deb.stat().st_mtime_ns, stat.st_mtime_ns)
                self.assertEqual(list(home.iterdir()), [])
                self.assertEqual(list(cwd.iterdir()), [])
            self.assertEqual(reports[0], reports[1])


if __name__ == "__main__":
    unittest.main()
