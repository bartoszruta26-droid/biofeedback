"""Check portable installer source resolution with only disposable file fixtures."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class InstallerCdpathTest(unittest.TestCase):
    def test_relative_launcher_uses_its_own_bundle_even_with_cdpath(self):
        bash = shutil.which("bash")
        self.assertIsNotNone(bash)
        for directory in ("bundle", "próba lokalna"):
            with self.subTest(directory=directory), tempfile.TemporaryDirectory(prefix="bio-cdpath-") as work:
                root = Path(work)
                actual = root / "caller" / directory
                alternate = root / "alternate" / directory
                home = root / "home"
                actual.mkdir(parents=True)
                alternate.mkdir(parents=True)
                home.mkdir()
                shutil.copyfile(SCRIPT, actual / "install.sh")
                for bundle, marker in ((actual, b"own fixture"), (alternate, b"other fixture")):
                    for name in ("biofeedback", "run.sh", "uninstall.sh"):
                        (bundle / name).write_bytes(marker)
                    (bundle / "biofeedback.desktop.in").write_text(
                        '[Desktop Entry]\nExec="@INSTALL_DIR@/run.sh"\n', encoding="utf-8"
                    )
                result = subprocess.run(
                    [bash, f"{directory}/install.sh"], cwd=actual.parent,
                    env={"PATH": os.defpath, "HOME": str(home), "CDPATH": str(alternate.parent)},
                    capture_output=True, timeout=10,
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                install = home / ".local/opt/biofeedback"
                self.assertEqual((install / "biofeedback").read_bytes(), b"own fixture")
                desktop = home / ".local/share/applications/biofeedback.desktop"
                self.assertIn(f'Exec="{install}/run.sh"', desktop.read_text(encoding="utf-8"))
                self.assertEqual((alternate / "biofeedback").read_bytes(), b"other fixture")


if __name__ == "__main__":
    unittest.main()
