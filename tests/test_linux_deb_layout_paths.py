"""Verify exact desktop integration paths using disposable, non-installed packages."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
ENTRY = "usr/share/applications/biofeedback.desktop"
BINARY = "usr/bin/biofeedback"
ICON = "usr/share/icons/hicolor/scalable/apps/biofeedback.svg"


@unittest.skipUnless(shutil.which("dpkg-deb"), "requires dpkg-deb")
class DebLayoutPathTests(unittest.TestCase):
    def test_same_basename_in_another_directory_is_not_the_required_member(self):
        files = {
            "DEBIAN/control": "Package: fake-biofeedback\nVersion: 1\nArchitecture: amd64\n"
            "Maintainer: Test <test@example.invalid>\nDescription: disposable fixture\n",
            BINARY: "synthetic payload, never launched\n",
            ENTRY: "[Desktop Entry]\nType=Application\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n",
            ICON: "<svg/>\n",
        }
        scenarios = (
            (None, None),
            (BINARY, "usr/local/bin/biofeedback"),
            (ENTRY, "usr/share/examples/biofeedback.desktop"),
            (ICON, "usr/share/pixmaps/biofeedback.svg"),
        )
        for required, misplaced in scenarios:
            with self.subTest(required=required), tempfile.TemporaryDirectory() as work:
                stage = Path(work) / "stage"
                for name, payload in files.items():
                    item = stage / (misplaced if name == required else name)
                    item.parent.mkdir(parents=True, exist_ok=True)
                    item.write_text(payload, encoding="utf-8")
                    if name == BINARY:
                        item.chmod(0o755)
                package = Path(work) / "fixture.deb"
                subprocess.run(["dpkg-deb", "--build", str(stage), str(package)],
                               check=True, capture_output=True, timeout=20)
                result = subprocess.run(
                    [sys.executable, str(CHECKER), str(package), "--arch", "amd64"],
                    capture_output=True, text=True, timeout=20,
                )
                if required is None:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("not installed or run", result.stdout)
                else:
                    self.assertEqual(result.returncode, 1, result.stderr)
                    self.assertIn(f"missing or empty regular file: /{required}", result.stderr)
                    self.assertNotIn("Desktop integration is present", result.stdout)
