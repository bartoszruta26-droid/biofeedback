#!/usr/bin/env python3
"""Offline acceptance of the desktop icon in a fictional Biofeedback DEB."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
ICON = "usr/share/icons/hicolor/scalable/apps/biofeedback.svg"


@unittest.skipUnless(shutil.which("dpkg-deb"), "dpkg-deb is required")
class LinuxDebDesktopIconTest(unittest.TestCase):
    def test_desktop_icon_must_be_present_and_nonempty(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for label, icon in (
                ("present", '<svg xmlns="http://www.w3.org/2000/svg"/>\n'),
                ("missing", None),
                ("empty", ""),
            ):
                with self.subTest(label=label):
                    stage = root / label
                    files = {
                        "DEBIAN/control": (
                            "Package: biofeedback-fixture\nVersion: 1.0\n"
                            "Architecture: amd64\nMaintainer: Fixture <fixture@example.test>\n"
                            "Description: Offline test package\n"
                        ),
                        "usr/bin/biofeedback": "not an executable application\n",
                        "usr/share/applications/biofeedback.desktop": (
                            "[Desktop Entry]\nType=Application\nName=Fixture\n"
                            "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n"
                        ),
                    }
                    if icon is not None:
                        files[ICON] = icon
                    for name, content in files.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        path.write_text(content, encoding="utf-8")
                    (stage / "usr/bin/biofeedback").chmod(0o755)
                    archive = root / (label + ".deb")
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group",
                                    str(stage), str(archive)], check=True,
                                   capture_output=True, timeout=30)
                    result = subprocess.run(
                        [sys.executable, str(CHECKER), str(archive), "--arch", "amd64"],
                        check=False, capture_output=True, text=True, timeout=30,
                    )
                    if label == "present":
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)
                    else:
                        self.assertEqual(result.returncode, 1)
                        self.assertIn("missing or empty regular file: /" + ICON, result.stderr)
                        self.assertFalse(result.stdout)


if __name__ == "__main__":
    unittest.main()
