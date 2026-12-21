"""Verify the current shortcut follows the selected synthetic install target."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class DistinctDestinationTest(unittest.TestCase):
    def test_second_target_updates_shortcut_without_overwriting_first_bundle(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            home, bundle = root / "home", root / "bundle"
            bundle.mkdir()
            (bundle / "install.sh").write_bytes(INSTALLER.read_bytes())
            program = bundle / "biofeedback"
            for name in ("run.sh", "uninstall.sh"):
                (bundle / name).write_bytes(b"#!/bin/bash\nexit 0\n")
            template = "[Desktop Entry]\nExec=@INSTALL_DIR@/run.sh\n"
            (bundle / "biofeedback.desktop.in").write_text(template, encoding="utf-8")
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            data = home / ".local/share/biofeedback/data/note.txt"
            data.parent.mkdir(parents=True)
            data.write_bytes(b"preserved synthetic data")
            parent = home / ".local/opt/biofeedback"
            first, second = parent / "fixture-a", parent / "fixture-b"
            for target, payload in ((first, b"synthetic A"), (second, b"synthetic B")):
                program.write_bytes(payload)
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh")], cwd=root,
                    env={"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C",
                         "BIOFEEDBACK_INSTALL_DIR": str(target)},
                    capture_output=True, text=True, encoding="utf-8", timeout=10,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual((target / "biofeedback").read_bytes(), payload)
                self.assertEqual(shortcut.read_text(encoding="utf-8"),
                                 template.replace("@INSTALL_DIR@", str(target)))
                self.assertEqual(data.read_bytes(), b"preserved synthetic data")
            self.assertEqual((first / "biofeedback").read_bytes(), b"synthetic A")
            self.assertEqual((second / "biofeedback").read_bytes(), b"synthetic B")


if __name__ == "__main__":
    unittest.main()
