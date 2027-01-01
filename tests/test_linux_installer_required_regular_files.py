"""Only synthetic bundles and isolated home directories are used."""
from pathlib import Path
import subprocess
import tempfile
import unittest

PACKAGING = Path(__file__).resolve().parents[1] / "packaging/linux"
REQUIRED = ("biofeedback", "run.sh", "uninstall.sh", "biofeedback.desktop.in")


class RequiredBundleFilesTest(unittest.TestCase):
    def test_a_directory_in_place_of_any_required_file_stops_before_updating(self):
        for bad in (None, *REQUIRED):
            with self.subTest(bad=bad), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                package = root / "synthetic-bundle"
                package.mkdir()
                home = root / "synthetic-home"
                installed = home / ".local/opt/biofeedback"
                installed.mkdir(parents=True)
                previous = installed / "biofeedback"
                previous.write_bytes(b"old synthetic program")
                desktop = home / ".local/share/applications/biofeedback.desktop"
                desktop.parent.mkdir(parents=True)
                desktop.write_bytes(b"old synthetic shortcut")
                for name in REQUIRED:
                    path = package / name
                    if name == bad:
                        path.mkdir()
                    elif name == "biofeedback":
                        path.write_bytes(b"new synthetic program")
                    else:
                        path.write_bytes((PACKAGING / name).read_bytes())
                (package / "package-revision.txt").write_text("new synthetic revision")
                result = self.install(package, home)

                if bad is None:
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(previous.read_bytes(), b"new synthetic program")
                    self.assertTrue((installed / "package-revision.txt").is_file())
                else:
                    self.assertEqual(result.returncode, 1)
                    self.assertIn(b"Niekompletny pakiet Biofeedback", result.stderr)
                    self.assertIn(f"brak czytelnego pliku {bad}".encode(), result.stderr)
                    self.assertEqual(previous.read_bytes(), b"old synthetic program")
                    self.assertEqual(desktop.read_bytes(), b"old synthetic shortcut")
                    self.assertFalse((installed / "package-revision.txt").exists())

    @staticmethod
    def install(package, home):
        script = package / "install.sh"
        script.write_bytes((PACKAGING / "install.sh").read_bytes())
        return subprocess.run(
            ["bash", str(script)], cwd=package.parent,
            env={"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C"},
            capture_output=True, timeout=10,
        )


if __name__ == "__main__":
    unittest.main()
