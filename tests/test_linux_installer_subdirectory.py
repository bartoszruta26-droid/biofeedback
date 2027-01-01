"""Check the package and menu destination for a non-default local install."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


SCRIPTS = Path(__file__).resolve().parents[1] / "packaging/linux"


class LinuxInstallerSubdirectoryTest(unittest.TestCase):
    def test_explicit_child_install_keeps_default_target_untouched(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-install-subdir-") as work:
            root = Path(work).resolve()
            bundle = root / "synthetic-bundle"
            bundle.mkdir()
            for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
                shutil.copyfile(SCRIPTS / name, bundle / name)
            payload = b"fictional package payload, never execute"
            (bundle / "biofeedback").write_bytes(payload)
            home = root / "synthetic-home"
            parent = home / ".local/opt/biofeedback"
            parent.mkdir(parents=True)
            default_payload = parent / "biofeedback"
            default_payload.write_bytes(b"old synthetic default")
            custom = parent / "Oddzielna próba"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            env = {"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C",
                   "BIOFEEDBACK_INSTALL_DIR": str(custom)}
            result = subprocess.run(
                ["bash", str(bundle / "install.sh")], cwd=root, env=env,
                capture_output=True, timeout=10,
            )
            self.assertEqual(result.returncode, 0, result)
            self.assertEqual(default_payload.read_bytes(), b"old synthetic default")
            self.assertFalse((parent / "run.sh").exists())
            self.assertEqual((custom / "biofeedback").read_bytes(), payload)
            self.assertTrue((custom / "run.sh").stat().st_mode & 0o100)
            exec_lines = [line for line in shortcut.read_text(encoding="utf-8").splitlines()
                          if line.startswith("Exec=")]
            self.assertEqual(exec_lines, [f'Exec="{custom / "run.sh"}"'])


if __name__ == "__main__":
    unittest.main()
