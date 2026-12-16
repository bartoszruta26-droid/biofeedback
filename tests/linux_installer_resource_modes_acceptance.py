"""Read-only assets remain read-only in a synthetic local installation."""
import os
from pathlib import Path
import shutil
import stat
import subprocess
from tempfile import TemporaryDirectory
import unittest

LINUX = Path(__file__).resolve().parents[1] / "packaging/linux"


class ResourceModeTest(unittest.TestCase):
    def test_launcher_mode_changes_do_not_change_source_or_resource_modes(self):
        with TemporaryDirectory() as tmp:
            root = Path(tmp)
            bundle = root / "bundle"
            home = root / "home"
            bundle.mkdir()
            home.mkdir()
            for name in ("install.sh", "biofeedback.desktop.in"):
                shutil.copyfile(LINUX / name, bundle / name)
            for name in ("biofeedback", "run.sh", "uninstall.sh"):
                file = bundle / name
                file.write_text("fictional placeholder\n", encoding="utf-8")
                file.chmod(0o644)
            asset = bundle / "assets/example.txt"
            asset.parent.mkdir()
            asset.write_bytes(b"synthetic asset")
            asset.chmod(0o444)

            target = home / ".local/opt/biofeedback"
            env = {**os.environ, "HOME": str(home), "BIOFEEDBACK_INSTALL_DIR": str(target)}
            subprocess.run(
                ["bash", "-c", 'umask 077; exec bash "$1"', "fixture", str(bundle / "install.sh")],
                check=True, cwd=root, timeout=10, capture_output=True, env=env,
            )
            mode = lambda path: stat.S_IMODE(path.stat().st_mode)
            for name in ("run.sh", "uninstall.sh"):
                self.assertEqual(mode(bundle / name), 0o644)
                self.assertEqual(mode(target / name), 0o744)
            self.assertEqual(mode(asset), 0o444)
            self.assertEqual(mode(target / "assets/example.txt"), 0o444)
            self.assertEqual((target / "assets/example.txt").read_bytes(), b"synthetic asset")


if __name__ == "__main__":
    unittest.main()
