"""Run the portable installer in a synthetic HOME with incomplete bundles."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"
REQUIRED = {
    "biofeedback": b"synthetic new executable",
    "run.sh": b"#!/usr/bin/env bash\nexit 0\n",
    "uninstall.sh": b"#!/usr/bin/env bash\nexit 0\n",
    "biofeedback.desktop.in": b"[Desktop Entry]\nExec=@INSTALL_DIR@/run.sh\n",
}


class MissingPayloadTest(unittest.TestCase):
    def test_incomplete_bundle_does_not_change_previous_installation(self):
        for missing in REQUIRED:
            with self.subTest(missing=missing), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                home = root / "home"
                bundle = root / "bundle"
                bundle.mkdir()
                (bundle / "install.sh").write_bytes(INSTALLER.read_bytes())
                for name, data in REQUIRED.items():
                    if name != missing:
                        (bundle / name).write_bytes(data)

                target = home / ".local/opt/biofeedback"
                target.mkdir(parents=True)
                program = target / "biofeedback"
                program.write_bytes(b"synthetic previous executable")
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                shortcut.parent.mkdir(parents=True)
                shortcut.write_bytes(b"synthetic previous shortcut")
                marker = target / "keep.txt"
                marker.write_bytes(b"unchanged synthetic file")
                env = {"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C"}
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh")], cwd=root, env=env,
                    capture_output=True, text=True, encoding="utf-8", timeout=10,
                )

                self.assertEqual(program.read_bytes(), b"synthetic previous executable")
                self.assertEqual(shortcut.read_bytes(), b"synthetic previous shortcut")
                self.assertEqual(marker.read_bytes(), b"unchanged synthetic file")
                self.assertEqual({p.name for p in target.iterdir()}, {"biofeedback", "keep.txt"})
                self.assertNotEqual(result.returncode, 0)
                self.assertIn(f"brak czytelnego pliku {missing}.", result.stderr)
                self.assertNotIn("Zainstalowano Biofeedback", result.stdout)


if __name__ == "__main__":
    unittest.main()
