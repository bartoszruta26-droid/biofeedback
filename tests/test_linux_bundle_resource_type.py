"""Check a Linux bundle whose required resources are directories, not files."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"
REQUIRED = ("biofeedback", "run.sh", "uninstall.sh", "biofeedback.desktop.in")


class InstallerResourceTypeTests(unittest.TestCase):
    def test_nonfile_resource_stops_before_copying_any_payload(self):
        for invalid in REQUIRED:
            with self.subTest(invalid=invalid), tempfile.TemporaryDirectory() as folder:
                root = Path(folder)
                bundle = root / "bundle"
                bundle.mkdir()
                shutil.copyfile(INSTALLER, bundle / "install.sh")
                for name in REQUIRED:
                    if name == invalid:
                        (bundle / name).mkdir()
                    else:
                        (bundle / name).write_bytes(b"fictional payload; not executable\n")
                (bundle / "not-copied.txt").write_bytes(b"fixture\n")
                home = root / "fake-home"
                install = home / ".local/opt/biofeedback"
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                install.mkdir(parents=True)
                old_marker = install / "old-fixture.txt"
                old_marker.write_bytes(b"previous fixture\n")
                shortcut.parent.mkdir(parents=True)
                shortcut.write_bytes(b"previous shortcut\n")
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh")], cwd=root,
                    env={"HOME": str(home), "USER": "fixture", "PATH": "/usr/bin:/bin", "LC_ALL": "C"},
                    capture_output=True, text=True, encoding="utf-8", timeout=10,
                )
                self.assertEqual(result.returncode, 1, result)
                self.assertIn("Niekompletny pakiet Biofeedback: brak czytelnego pliku " + invalid,
                              result.stderr)
                self.assertEqual(result.stdout, "")
                self.assertEqual(sorted(path.name for path in install.iterdir()), [old_marker.name])
                self.assertEqual(old_marker.read_bytes(), b"previous fixture\n")
                self.assertEqual(shortcut.read_bytes(), b"previous shortcut\n")


if __name__ == "__main__":
    unittest.main()
