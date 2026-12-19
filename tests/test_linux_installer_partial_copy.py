"""Run the actual installer only against disposable synthetic files."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest

INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"


class PartialCopyTests(unittest.TestCase):
    def test_partial_copy_keeps_the_existing_shortcut_and_reports_failure(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            home, bundle, mockbin = (root / part for part in ("home", "bundle", "bin"))
            for folder in (home, bundle, mockbin):
                folder.mkdir()
            shutil.copyfile(INSTALLER, bundle / "install.sh")
            for name in ("biofeedback", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
                (bundle / name).write_text("only synthetic\n", encoding="utf-8")
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            shortcut.parent.mkdir(parents=True)
            shortcut.write_text("unchanged previous shortcut\n", encoding="utf-8")
            marker = home / ".local/opt/biofeedback/partial"
            mock = mockbin / "cp"
            mock.write_text('#!/bin/sh\nprintf partial > "$FIXTURE_PARTIAL"\nprintf "copy detail\\n" >&2\nexit 23\n', encoding="utf-8")
            mock.chmod(0o755)
            env = dict(os.environ, HOME=str(home), PATH=str(mockbin) + os.pathsep + os.environ["PATH"],
                       BIOFEEDBACK_INSTALL_DIR=str(marker.parent), FIXTURE_PARTIAL=str(marker))
            result = subprocess.run(["bash", str(bundle / "install.sh")], env=env, cwd=root,
                                    text=True, capture_output=True, timeout=5, check=False)
            self.assertEqual(result.returncode, 23)
            self.assertEqual(marker.read_text(), "partial")
            self.assertEqual(shortcut.read_text(), "unchanged previous shortcut\n")
            self.assertIn("copy detail", result.stderr)
            self.assertIn("Instalacja może być niepełna", result.stderr)
            self.assertIn("Skrót nie został zaktualizowany", result.stderr)
            self.assertNotIn("Zainstalowano Biofeedback", result.stdout)


if __name__ == "__main__":
    unittest.main()
