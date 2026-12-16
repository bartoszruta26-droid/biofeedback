#!/usr/bin/env python3
"""Check that optional desktop actions do not override the primary launcher."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebDesktopActionScopeTest(unittest.TestCase):
    def test_desktop_action_does_not_supply_or_override_primary_exec(self):
        good = "[Desktop Entry]\nType=Application\nName=Próba\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n"
        good = good + "Actions=Fixture;\n"
        action = "\n[Desktop Action Fixture]\nName=Próba akcji\nName[en]=Fixture action\n"
        cases = (
            ("separate", good + action + "Exec=fixture-other-action\n", None),
            ("missing-primary", good.replace("Exec=biofeedback\n", "") +
             action + "Exec=biofeedback\n", "Exec"),
            ("wrong-primary", good.replace("Exec=biofeedback", "Exec=wrong-application") +
             action + "Exec=biofeedback\n", "Exec"),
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
