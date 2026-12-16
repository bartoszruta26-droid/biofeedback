"""Synthetic check of default and explicit local installation destinations."""
from pathlib import Path
from tempfile import TemporaryDirectory
import shutil
import subprocess
import unittest


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class BundleDestinationTest(unittest.TestCase):
    def test_empty_and_unset_destination_use_default_but_explicit_child_is_honored(self):
        for setting in (None, "", "local-copy"):
            with self.subTest(setting=setting), TemporaryDirectory() as tmp:
                root = Path(tmp)
                home = root / "fictional home"
                home.mkdir()
                bundle = root / "fixture"
                bundle.mkdir()
                shutil.copyfile(INSTALLER, bundle / "install.sh")
                for name in ("biofeedback", "run.sh", "uninstall.sh"):
                    (bundle / name).write_bytes(("fictional " + name + "\n").encode())
                (bundle / "biofeedback.desktop.in").write_text(
                    '[Desktop Entry]\nExec="@INSTALL_DIR@/run.sh"\n', encoding="utf-8"
                )
                default = home / ".local/opt/biofeedback"
                expected = default / setting if setting else default
                env = {"HOME": str(home), "USER": "fixture", "PATH": "/usr/bin:/bin", "LC_ALL": "C"}
                if setting is not None:
                    env["BIOFEEDBACK_INSTALL_DIR"] = str(expected) if setting else ""
                run = subprocess.run(
                    ["bash", str(bundle / "install.sh")], cwd=root, env=env,
                    capture_output=True, encoding="utf-8", timeout=10,
                )
                self.assertEqual(run.returncode, 0, (run.stdout, run.stderr))
                self.assertIn(f"Zainstalowano Biofeedback w: {expected}", run.stdout)
                self.assertEqual((expected / "biofeedback").read_bytes(), (bundle / "biofeedback").read_bytes())
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                self.assertEqual(shortcut.read_text(encoding="utf-8"),
                                 f'[Desktop Entry]\nExec="{expected}/run.sh"\n')
                if setting:
                    self.assertFalse((default / "biofeedback").exists())


if __name__ == "__main__":
    unittest.main()
