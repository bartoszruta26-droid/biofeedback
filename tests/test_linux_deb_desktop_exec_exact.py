#!/usr/bin/env python3
"""Test the exact Biofeedback menu command on non-executable-content DEBs."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebDesktopExecExact(unittest.TestCase):
    def test_labels_allow_percent_but_launcher_requires_its_bare_command(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory() as directory:
            for index, value in enumerate(("biofeedback", "/usr/bin/biofeedback", "biofeedback %f")):
                with self.subTest(exec_field=value):
                    stage = Path(directory) / ("fixture-" + str(index))
                    for name, content in {
                        "DEBIAN/control": ("Package: fixture-menu\nVersion: 1\nArchitecture: amd64\n"
                                           "Maintainer: Fixture <fixture@example.invalid>\n"
                                           "Description: Synthetic metadata\n"),
                        BINARY: "This data file is not a program.\n",
                        ICON: '<svg xmlns="http://www.w3.org/2000/svg"/>\n',
                        DESKTOP: ("[Desktop Entry]\nType=Application\nName=Próba 100%\n"
                                  f"Exec={value}\nIcon=biofeedback\nTerminal=false\n"),
                    }.items():
                        item = stage / name
                        item.parent.mkdir(parents=True, exist_ok=True)
                        item.write_text(content, encoding="utf-8")
                    (stage / BINARY).chmod(0o755)
                    archive = stage.with_suffix(".deb")
                    subprocess.run(
                        ["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                        capture_output=True, check=True, timeout=15,
                    )
                    checked = subprocess.run(
                        [sys.executable, checker, archive, "--arch", "amd64"],
                        capture_output=True, text=True, timeout=15,
                    )
                    if index == 0:
                        self.assertEqual(checked.returncode, 0, checked.stderr)
                        self.assertIn("not installed or run", checked.stdout)
                    else:
                        self.assertEqual(checked.returncode, 1)
                        self.assertIn("desktop entry Exec must be 'biofeedback'", checked.stderr)
                        self.assertEqual(checked.stdout, "")


if __name__ == "__main__":
    unittest.main()
