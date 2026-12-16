#!/usr/bin/env python3
"""Verify an ordinary local DEB whose filename starts with a dash."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebDashFilenameTest(unittest.TestCase):
    def test_relative_dash_filename_is_not_forwarded_as_a_dpkg_option(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-dash-") as work:
            directory = Path(work)
            stage = directory / "staged"
            for name, content in (
                ("DEBIAN/control", "Package: biofeedback-fixture\nVersion: 1\n"
                 "Architecture: amd64\nMaintainer: Fixture <fixture@example.test>\n"
                 "Description: Fictional archive\n"),
                (BINARY, "Synthetic data; not a program.\n"),
                (DESKTOP, "[Desktop Entry]\nType=Application\nName=Próba\n"
                 "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n"),
                (ICON, '<svg xmlns="http://www.w3.org/2000/svg"/>\n'),
            ):
                path = stage / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(content, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            archive = directory / "-fixture.deb"
            subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                           check=True, capture_output=True, timeout=30)

            for extra in (("./-fixture.deb",), ("--", "-fixture.deb"),
                          (str(archive),)):
                with self.subTest(extra=extra):
                    result = subprocess.run(
                        [sys.executable, checker, "--arch", "amd64", *extra],
                        cwd=directory, capture_output=True, text=True, timeout=20,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("not installed or run", result.stdout)
                    self.assertEqual(result.stderr, "")


if __name__ == "__main__":
    unittest.main()
