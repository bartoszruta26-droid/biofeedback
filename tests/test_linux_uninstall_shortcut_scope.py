"""Only the exact desktop shortcut is removed in a synthetic home."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class ShortcutScope(unittest.TestCase):
    def test_neighbor_shortcuts_and_data_remain_after_normal_uninstall(self):
        with tempfile.TemporaryDirectory() as directory:
            home = Path(directory)
            install = home / ".local/opt/biofeedback"
            install.mkdir(parents=True)
            (install / "fixture-app").write_bytes(b"app")
            apps = home / ".local/share/applications"
            apps.mkdir(parents=True)
            actual = apps / "biofeedback.desktop"
            actual.write_bytes(b"fixture shortcut")
            neighbors = {
                apps / "biofeedback-notatki.desktop": b"notatki",
                apps / "inne.desktop": b"drugi skrot",
            }
            for path, value in neighbors.items():
                path.write_bytes(value)
            data = home / ".local/share/biofeedback/data"
            data.mkdir(parents=True)
            fixture = data / "notatka.txt"
            fixture.write_bytes(b"keep this")
            result = subprocess.run(
                ["bash", str(SCRIPT)], cwd=home,
                env={"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C"},
                input=b"", capture_output=True, timeout=10, check=False,
            )
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertFalse(install.exists())
            self.assertFalse(actual.exists())
            self.assertEqual({path: path.read_bytes() for path in apps.iterdir()}, neighbors)
            self.assertEqual(fixture.read_bytes(), b"keep this")
