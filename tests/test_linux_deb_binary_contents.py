#!/usr/bin/env python3
"""Check for a real, nonempty application file in synthetic DEB packages."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebBinaryContentsTest(unittest.TestCase):
    def test_binary_member_must_exist_and_be_nonempty(self):
        good = "[Desktop Entry]\nType=Application\nName=Próba\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n"
        cases = (("present", "Fictional bytes\n"), ("empty", ""), ("missing", None))
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-fields-") as work:
            for label, payload in cases:
                with self.subTest(case=label):
                    stage = Path(work) / label
                    for name, content in (
                        ("DEBIAN/control", "Package: biofeedback-fixture\nVersion: 1\n"
                         "Architecture: amd64\nMaintainer: Fixture <fixture@example.test>\n"
                         "Description: Non-installation fixture\n"),
                        (DESKTOP, good),
                        (ICON, '<svg xmlns="http://www.w3.org/2000/svg"/>\n'),
                    ):
                        file = stage / name
                        file.parent.mkdir(parents=True, exist_ok=True)
                        file.write_text(content, encoding="utf-8")
                    if payload is not None:
                        (stage / BINARY).parent.mkdir(parents=True)
                        (stage / BINARY).write_text(payload)
                        (stage / BINARY).chmod(0o755)
                    archive = stage.with_suffix(".deb")
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                                   check=True, capture_output=True, timeout=30)
                    result = subprocess.run([sys.executable, checker, archive, "--arch", "amd64"],
                                            capture_output=True, text=True, timeout=30)
                    if label != "present":
                        self.assertEqual(result.returncode, 1, result.stderr)
                        self.assertIn("missing or empty regular file: /" + BINARY, result.stderr)
                        self.assertEqual(result.stdout, "")
                    else:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)


if __name__ == "__main__":
    unittest.main()
