"""Verify diagnostics for a failed desktop shortcut removal, without real data."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallShortcutFailureTest(unittest.TestCase):
    def test_shortcut_failure_after_app_removal_skips_data(self):
        with tempfile.TemporaryDirectory() as temp:
            home = Path(temp)
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            data = home / ".local/share/biofeedback/data/probe"
            bin_dir = home / "bin"
            marker = home / "rm-calls"
            for directory in (install, shortcut.parent, data.parent, bin_dir):
                directory.mkdir(parents=True)
            (install / "dummy").write_text("temporary")
            shortcut.write_text("test shortcut")
            data.write_text("synthetic data")
            fake_rm = bin_dir / "rm"
            fake_rm.write_text(
                "#!/bin/bash\n"
                'printf "%s\\n" "$3" >> "$TEST_MARKER"\n'
                'if [[ "$#" != 3 ]]; then exit 99; fi\n'
                'case "$1:$2:$3" in\n'
                '  "-rf:--:$TEST_INSTALL_DIR") exec /bin/rm "$@" ;;\n'
                '  "-f:--:$TEST_SHORTCUT") printf "synthetic shortcut failure\\n" >&2; exit 38 ;;\n'
                '  *) exit 99 ;;\n'
                'esac\n'
            )
            fake_rm.chmod(0o755)
            result = subprocess.run(
                ["bash", str(SCRIPT)],
                env={
                    "HOME": str(home),
                    "PATH": f"{bin_dir}:{os.defpath}",
                    "BIOFEEDBACK_REMOVE_DATA": "1",
                    "TEST_INSTALL_DIR": str(install),
                    "TEST_SHORTCUT": str(shortcut),
                    "TEST_MARKER": str(marker),
                },
                input="USUŃ DANE POMIAROWE\n",
                encoding="utf-8",
                capture_output=True,
                timeout=10,
            )
            self.assertEqual(result.returncode, 38, result.stderr)
            self.assertFalse(install.exists())
            self.assertEqual(shortcut.read_text(), "test shortcut")
            self.assertEqual(data.read_text(), "synthetic data")
            self.assertEqual(marker.read_text().splitlines(), [str(install), str(shortcut)])
            self.assertNotIn("Usunięto", result.stdout)
            self.assertNotIn("USUŃ DANE POMIAROWE", result.stdout)
            self.assertIn("synthetic shortcut failure", result.stderr)
            self.assertIn("nie udało się usunąć skrótu Biofeedback (kod 38)", result.stderr)
            self.assertIn("Danych nie zmieniono", result.stderr)


if __name__ == "__main__":
    unittest.main()
