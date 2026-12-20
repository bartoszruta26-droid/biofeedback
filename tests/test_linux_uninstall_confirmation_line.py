"""An incomplete confirmation line must not authorize synthetic data removal."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
PHRASE = "USUŃ DANE POMIAROWE"


class UninstallConfirmationLineTests(unittest.TestCase):
    def assert_rejected(self, reply):
        with tempfile.TemporaryDirectory() as work:
            home = Path(work).resolve()
            data = home / ".local/share/biofeedback/data/probe"
            data.parent.mkdir(parents=True)
            data.write_bytes(b"synthetic fixture")
            result = subprocess.run(
                ["bash", str(SCRIPT)], cwd=home, input=reply,
                env={"HOME": str(home), "PATH": os.defpath, "LC_ALL": "C",
                     "BIOFEEDBACK_REMOVE_DATA": "1"},
                capture_output=True, encoding="utf-8", timeout=5,
            )
            self.assertEqual(result.returncode, 1, result)
            self.assertIn("Wpisz dokładnie", result.stdout)
            self.assertIn("Anulowano usuwanie danych.", result.stdout + result.stderr)
            self.assertNotIn("Usunięto", result.stdout)
            self.assertEqual(data.read_bytes(), b"synthetic fixture")

    def test_exact_phrase_cut_off_by_eof_is_not_submitted(self):
        self.assert_rejected(PHRASE)

    def test_phrase_on_second_line_does_not_override_first_reply(self):
        self.assert_rejected("NIE\n" + PHRASE + "\n")


if __name__ == "__main__":
    unittest.main()
