"""Check normal destination spellings using an isolated, synthetic bundle."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest


LINUX = Path(__file__).resolve().parents[1] / "packaging/linux"


class InstallDestinationTest(unittest.TestCase):
    def test_normalizes_destination_without_changing_copy_or_shortcut_target(self):
        for spelling in ("nested//session/", "nested/./session"):
            with self.subTest(spelling=spelling), TemporaryDirectory() as tmp:
                root = Path(tmp).resolve()
                home, bundle, work = (root / name for name in ("fixture home", "bundle", "work"))
                for folder in (home, bundle, work):
                    folder.mkdir()
                for file in ("install.sh", "biofeedback.desktop.in"):
                    shutil.copyfile(LINUX / file, bundle / file)
                for file in ("biofeedback", "run.sh", "uninstall.sh"):
                    (bundle / file).write_text(f"synthetic {file}\n", encoding="utf-8")
                data = home / ".local/share/biofeedback/data/synthetic.txt"
                data.parent.mkdir(parents=True)
                data.write_bytes(b"retained")
                base = home / ".local/opt/biofeedback"
                target = base / "nested/session"
                result = subprocess.run(
                    ["bash", str(bundle / "install.sh")],
                    cwd=work, capture_output=True, text=True, check=True, timeout=10,
                    env={**os.environ, "HOME": str(home), "BIOFEEDBACK_INSTALL_DIR": f"{base}/{spelling}"},
                )
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                self.assertIn(f'Exec="{target}/run.sh"', shortcut.read_text(encoding="utf-8").splitlines())
                self.assertIn(f"Zainstalowano Biofeedback w: {target}", result.stdout)
                self.assertEqual((target / "biofeedback").read_bytes(), b"synthetic biofeedback\n")
                self.assertEqual(data.read_bytes(), b"retained")
                self.assertEqual(list(work.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
