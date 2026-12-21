"""Check menu visibility and its executable gate in synthetic DEB packages."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class DebMenuVisibilityTest(unittest.TestCase):
    def test_explicit_and_default_visibility_and_each_hidden_flag(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        entry = ("[Desktop Entry]\nType=Application\nName=Fixture\n"
                 "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n")
        cases = (
            ("default", "", None),
            ("visible", "NoDisplay=false\nHidden=false\n", None),
            ("no-display", "NoDisplay=true\nHidden=false\n", "NoDisplay"),
            ("hidden", "NoDisplay=false\nHidden=true\n", "Hidden"),
            ("try-name", "TryExec=biofeedback\n", None),
            ("try-absolute", "TryExec=/usr/bin/biofeedback\n", None),
            ("try-other-name", "TryExec=unrelated-fixture\n", "TryExec"),
            ("try-other-path", "TryExec=/opt/fixture/biofeedback\n", "TryExec"),
            ("try-empty", "TryExec=\n", "TryExec"),
        )
        with tempfile.TemporaryDirectory() as work:
            for label, flags, rejected in cases:
                with self.subTest(case=label):
                    stage = Path(work) / label
                    for name, value in {
                        "DEBIAN/control": ("Package: fixture-visibility\nVersion: 1\n"
                                           "Architecture: amd64\n"
                                           "Maintainer: Test <test@example.invalid>\n"
                                           "Description: Synthetic menu visibility\n"),
                        BINARY: "not an application\n",
                        ICON: '<svg xmlns="http://www.w3.org/2000/svg"/>\n',
                        DESKTOP: entry + flags,
                    }.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        path.write_text(value, encoding="utf-8")
                    (stage / BINARY).chmod(0o755)
                    archive = stage.with_suffix(".deb")
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                                   capture_output=True, check=True, timeout=15)
                    result = subprocess.run([sys.executable, checker, archive, "--arch", "amd64"],
                                            capture_output=True, text=True, timeout=15)
                    if rejected:
                        self.assertEqual(result.returncode, 1, result.stderr)
                        self.assertIn(f"desktop entry {rejected} must", result.stderr)
                        self.assertEqual(result.stdout, "")
                    else:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)


if __name__ == "__main__":
    unittest.main()
