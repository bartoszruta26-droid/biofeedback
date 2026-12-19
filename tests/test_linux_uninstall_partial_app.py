"""Exercise partial app removal using temporary files and a synthetic rm failure."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallPartialAppTest(unittest.TestCase):
    def test_partial_app_failure_keeps_shortcut_and_data(self):
        with tempfile.TemporaryDirectory() as temp:
            home = Path(temp)
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            data = home / ".local/share/biofeedback/data/probe"
            bin_dir = home / "bin"
            install.mkdir(parents=True)
            shortcut.parent.mkdir(parents=True)
            data.parent.mkdir(parents=True)
            bin_dir.mkdir()
            (install / "removed").write_text("temporary")
            (install / "still-there").write_text("temporary")
            shortcut.write_text("test shortcut")
            data.write_text("synthetic data")
            marker = home / "rm-calls"
            fake_rm = bin_dir / "rm"
            fake_rm.write_text(
                "#!/bin/bash\n"
                'printf "rm\\n" >> "$TEST_MARKER"\n'
                'if [[ "$#" != 3 || "$3" != "$TEST_INSTALL_DIR" ]]; then exit 99; fi\n'
                'unlink -- "$TEST_INSTALL_DIR/removed"\n'
                'printf "synthetic rm failure\\n" >&2\n'
                "exit 37\n"
            )
            fake_rm.chmod(0o755)
            result = subprocess.run(
                ["bash", str(SCRIPT)],
                env={
                    "HOME": str(home),
                    "PATH": f"{bin_dir}:{os.defpath}",
                    "BIOFEEDBACK_REMOVE_DATA": "1",
                    "TEST_INSTALL_DIR": str(install),
                    "TEST_MARKER": str(marker),
                },
                input="USUŃ DANE POMIAROWE\n",
                encoding="utf-8",
                capture_output=True,
                timeout=10,
            )
            self.assertEqual(result.returncode, 37, result.stderr)
            self.assertFalse((install / "removed").exists())
            self.assertTrue((install / "still-there").is_file())
            self.assertEqual(shortcut.read_text(), "test shortcut")
            self.assertEqual(data.read_text(), "synthetic data")
            self.assertEqual(marker.read_text(), "rm\n")
            self.assertNotIn("Usunięto", result.stdout)
            self.assertIn("synthetic rm failure", result.stderr)
            self.assertIn("Nie udało się usunąć całego katalogu aplikacji (kod 37)", result.stderr)
            self.assertIn("skrótu i danych nie zmieniono", result.stderr)


if __name__ == "__main__":
    unittest.main()
