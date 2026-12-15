"""Exercise the desktop package check with disposable .deb fixtures."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")


@unittest.skipUnless(shutil.which("dpkg-deb"), "requires dpkg-deb")
class DebianArchClaimTests(unittest.TestCase):
    def test_arch_field_must_match_requested_arch_even_for_valid_layout(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-probe-") as work:
            root = Path(work)
            for architecture, other in (("amd64", "arm64"), ("arm64", "amd64")):
                with self.subTest(architecture=architecture):
                    stage = root / architecture
                    files = {
                        "DEBIAN/control": "Package: fake-biofeedback\nVersion: 1\n"
                        f"Architecture: {architecture}\nMaintainer: Test <test@example.invalid>\n"
                        "Description: disposable fixture\n",
                        "usr/bin/biofeedback": "fixture, not executable code\n",
                        "usr/share/applications/biofeedback.desktop":
                            "[Desktop Entry]\nType=Application\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n",
                        "usr/share/icons/hicolor/scalable/apps/biofeedback.svg": "<svg/>\n",
                    }
                    for name, data in files.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        path.write_text(data, encoding="utf-8")
                    (stage / "usr/bin/biofeedback").chmod(0o755)
                    artifact = root / f"fixture-{architecture}.deb"
                    subprocess.run(["dpkg-deb", "--build", str(stage), str(artifact)],
                                   check=True, capture_output=True, timeout=20)
                    def check(arch):
                        return subprocess.run([sys.executable, str(CHECKER), str(artifact), "--arch", arch],
                                              capture_output=True, text=True, timeout=20)
                    correct = check(architecture)
                    self.assertEqual(correct.returncode, 0, correct.stderr)
                    mismatch = check(other)
                    self.assertEqual(mismatch.returncode, 1, mismatch.stdout)
                    self.assertIn(f"architecture is '{architecture}', expected '{other}'", mismatch.stderr)
                    self.assertNotIn("Desktop integration is present", mismatch.stdout)
