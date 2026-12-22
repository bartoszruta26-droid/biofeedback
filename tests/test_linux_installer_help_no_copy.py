"""Help and invalid arguments never copy a synthetic package."""

from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class LinuxInstallerHelpTest(unittest.TestCase):
    def test_help_and_unknown_arguments_leave_existing_files_untouched(self):
        for args, code in ((["--help"], 0), (["-h"], 0), (["--unknown"], 2),
                           (["--help", "extra"], 2)):
            with self.subTest(args=args), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                home = root / "synthetic-home"
                install = home / ".local/opt/biofeedback"
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                bundle = root / "synthetic-bundle"
                for folder in (install, shortcut.parent, bundle):
                    folder.mkdir(parents=True)
                shutil.copyfile(INSTALLER, bundle / "install.sh")
                (bundle / "biofeedback").write_bytes(b"new synthetic bundle")
                (bundle / "run.sh").write_bytes(b"#!/bin/sh\n")
                (bundle / "uninstall.sh").write_bytes(b"#!/bin/sh\n")
                (bundle / "biofeedback.desktop.in").write_bytes(b"Exec=@INSTALL_DIR@/run.sh\n")
                (install / "biofeedback").write_bytes(b"old synthetic copy")
                shortcut.write_bytes(b"old synthetic shortcut")
                env = {"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C", "USER": "fixture-user"}
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh"), *args], cwd=root, env=env,
                    capture_output=True, encoding="utf-8", timeout=5,
                )

                self.assertEqual((install / "biofeedback").read_bytes(), b"old synthetic copy")
                self.assertEqual(shortcut.read_bytes(), b"old synthetic shortcut")
                self.assertEqual(list(install.iterdir()), [install / "biofeedback"])
                self.assertEqual(result.returncode, code)
                if code == 0:
                    self.assertIn("Uzycie: bash install.sh", result.stdout)
                    self.assertIn("bez argumentow", result.stdout)
                    self.assertEqual(result.stderr, "")
                else:
                    self.assertIn("Uzycie: bash install.sh", result.stderr)
                    self.assertEqual(result.stdout, "")
