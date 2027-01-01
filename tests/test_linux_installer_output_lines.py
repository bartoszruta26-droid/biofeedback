"""The installer reports separate lines without touching a real user directory."""
from pathlib import Path
import os
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

PACKAGING = Path(__file__).resolve().parents[1] / "packaging/linux"


class InstallerOutputLinesTest(unittest.TestCase):
    def run_installer(self, root, refuse=False):
        root = Path(root)
        home, bundle, tools = (root / name for name in ("home", "bundle", "tools"))
        for directory in (home, bundle, tools):
            directory.mkdir()
        for name in ("install.sh", "biofeedback.desktop.in"):
            shutil.copyfile(PACKAGING / name, bundle / name)
        for name in ("biofeedback", "run.sh", "uninstall.sh"):
            (bundle / name).write_bytes(b"synthetic bundle only\n")
        stub = tools / "id"
        stub.write_bytes(b"#!/bin/sh\nprintf '%s\\n' 'audio video'\n")
        stub.chmod(0o755)
        env = {"HOME": str(home), "PATH": str(tools) + os.pathsep + os.defpath,
               "USER": "fixture-user"}
        if refuse:
            env["BIOFEEDBACK_INSTALL_DIR"] = str(home)
        return home, subprocess.run(["bash", bundle / "install.sh"], cwd=root,
                                    env=env, text=True, capture_output=True, timeout=10)

    def test_advisory_and_success_use_real_line_endings(self):
        with TemporaryDirectory() as work:
            home, result = self.run_installer(work)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stderr, "")
            lines = result.stdout.splitlines()
            self.assertTrue(any(line.startswith("Użytkownik nie należy do grupy") for line in lines))
            self.assertIn("  sudo usermod -aG dialout fixture-user", lines)
            self.assertIn("Zainstalowano Biofeedback w: " + str(home / ".local/opt/biofeedback"), lines)
            self.assertIn("Dane użytkownika i pacjentów nie są nadpisywane przez instalator.", lines)
            self.assertTrue(result.stdout.endswith("\n"))
            self.assertNotIn(r"\n", result.stdout)

    def test_refused_target_prints_one_complete_error_line_and_writes_nothing(self):
        with TemporaryDirectory() as work:
            home, result = self.run_installer(work, refuse=True)
            self.assertEqual(result.returncode, 1)
            self.assertEqual(result.stdout, "")
            self.assertEqual(result.stderr, f"Niebezpieczna ścieżka instalacji: {home}\n")
            self.assertEqual(list(home.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
