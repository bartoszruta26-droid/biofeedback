"""Check local uninstall selection in disposable homes; never use the caller's HOME."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class LinuxUninstallSelection(unittest.TestCase):
    def test_removes_only_selected_bundle_and_its_menu_shortcut(self):
        for slot in ("stable", "preview"):
            with self.subTest(slot=slot), tempfile.TemporaryDirectory(prefix="bf-remove-selection-") as tmp:
                home = Path(tmp) / "fixture home"
                root = home / ".local/opt/biofeedback"
                menu = home / ".local/share/applications"
                stable = root / "stable"
                preview = root / "preview"
                data = home / ".local/share/biofeedback/data"
                for path in (stable, preview, menu, data):
                    path.mkdir(parents=True, exist_ok=True)
                fake_binary = "application"
                (stable / fake_binary).write_bytes(b"stable fixture")
                (preview / fake_binary).write_bytes(b"preview fixture")
                (menu / "biofeedback.desktop").write_bytes(b"biofeedback link fixture")
                other = menu / "unrelated.desktop"
                other.write_bytes(b"other link fixture")
                kept = data / "synthetic.txt"
                kept.write_bytes(b"synthetic fixture")
                chosen = root / slot
                sibling = preview if slot == "stable" else stable
                saved_sibling = (sibling / fake_binary).read_bytes()
                bash = shutil.which("bash")
                self.assertIsNotNone(bash)
                result = subprocess.run(
                    [bash, str(SCRIPT)], cwd=tmp, stdin=subprocess.DEVNULL,
                    capture_output=True, timeout=10, check=False, env={
                        "PATH": os.defpath, "HOME": str(home),
                        "BIOFEEDBACK_INSTALL_DIR": str(chosen),
                    },
                )
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertFalse((menu / "biofeedback.desktop").exists())
                self.assertTrue(root.is_dir())
                self.assertFalse(chosen.exists())
                self.assertEqual((sibling / fake_binary).read_bytes(), saved_sibling)
                self.assertEqual(other.read_bytes(), b"other link fixture")
                self.assertEqual(kept.read_bytes(), b"synthetic fixture")


if __name__ == "__main__":
    unittest.main()
