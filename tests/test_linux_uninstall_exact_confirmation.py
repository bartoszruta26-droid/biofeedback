"""Only the exact typed confirmation may remove a temporary fixture."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory
import unittest


class UninstallExactConfirmationTests(unittest.TestCase):
    def test_extra_spaces_and_missing_accent_do_not_confirm_removal(self):
        script = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
        exact = "USUŃ DANE POMIAROWE"
        for value in (exact+" ", " "+exact, "USUN DANE POMIAROWE"):
            with self.subTest(value=value), TemporaryDirectory() as directory:
                home = Path(directory).resolve()
                install = home / ".local/opt/biofeedback"
                marker = home / ".local/share/biofeedback/data/fixture.txt"
                install.mkdir(parents=True)
                marker.parent.mkdir(parents=True)
                marker.write_bytes(b"fictional fixture")
                env = dict(os.environ, HOME=str(home), BIOFEEDBACK_INSTALL_DIR=str(install),
                           BIOFEEDBACK_DATA_DIR=str(marker.parent), BIOFEEDBACK_REMOVE_DATA="1")
                result = subprocess.run(["bash", str(script)], input=(value+"\n").encode(),
                                        capture_output=True, env=env, check=False, timeout=5)
                self.assertEqual(result.returncode, 1, result)
                self.assertIn("Anulowano usuwanie danych.".encode(), result.stdout)
                self.assertNotIn("Usunięto pliki aplikacji i dane".encode(), result.stdout)
                self.assertEqual(marker.read_bytes(), b"fictional fixture")
