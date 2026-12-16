#!/usr/bin/env python3
"""Check launcher metadata in offline, synthetic Biofeedback DEB packages."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebDesktopFieldsTest(unittest.TestCase):
    def test_wrong_desktop_fields_fail_before_installation(self):
        good = "[Desktop Entry]\nType=Application\nName=Próba\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n"
        cases = (
            ("valid", good, None),
            ("unrelated-default-group", good + "\n[DEFAULT]\nHidden=true\n", None),
            ("exec-only-in-other-group", good.replace("Exec=biofeedback\n", "")
             + "\n[DEFAULT]\nExec=biofeedback\n", "Exec"),
            ("icon-only-in-other-group", good.replace("Icon=biofeedback\n", "")
             + "\n[DEFAULT]\nIcon=biofeedback\n", "Icon"),
            ("wrong-type", good.replace("Type=Application", "Type=Link"), "Type"),
            ("wrong-launcher", good.replace("Exec=biofeedback", "Exec=fixture"), "Exec"),
            ("wrong-key-case", good.replace("Exec=biofeedback", "exec=biofeedback"), "Exec"),
            ("wrong-icon", good.replace("Icon=biofeedback", "Icon=fixture"), "Icon"),
            ("wrong-terminal", good.replace("Terminal=false", "Terminal=true"), "Terminal"),
        )
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-fields-") as work:
            for label, desktop_text, invalid_field in cases:
                with self.subTest(case=label):
                    stage = Path(work) / label
                    for name, content in (
                        ("DEBIAN/control", "Package: biofeedback-fixture\nVersion: 1\n"
                         "Architecture: amd64\nMaintainer: Fixture <fixture@example.test>\n"
                         "Description: Non-installation fixture\n"),
                        (DESKTOP, desktop_text),
                        (BINARY, "Synthetic data; not a program.\n"),
                        (ICON, '<svg xmlns="http://www.w3.org/2000/svg"/>\n'),
                    ):
                        file = stage / name
                        file.parent.mkdir(parents=True, exist_ok=True)
                        file.write_text(content, encoding="utf-8")
                    (stage / BINARY).chmod(0o755)
                    archive = stage.with_suffix(".deb")
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                                   check=True, capture_output=True, timeout=30)
                    result = subprocess.run([sys.executable, checker, archive, "--arch", "amd64"],
                                            capture_output=True, text=True, timeout=30)
                    if invalid_field:
                        self.assertEqual(result.returncode, 1, result.stderr)
                        self.assertIn("desktop entry " + invalid_field + " must be", result.stderr)
                        self.assertEqual(result.stdout, "")
                    else:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)


if __name__ == "__main__":
    unittest.main()
