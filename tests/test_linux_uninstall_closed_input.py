"""A closed confirmation input cannot authorize synthetic data removal."""
from pathlib import Path
import subprocess
import tempfile
import unittest


class UninstallClosedInputTest(unittest.TestCase):
    def test_closed_confirmation_keeps_fixture_and_default_retry_keeps_it(self):
        uninstall = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
        with tempfile.TemporaryDirectory(prefix="biofeedback-uninstall-eof-") as temp:
            home = Path(temp).resolve()
            install = home / ".local/opt/biofeedback"
            data = home / ".local/share/biofeedback/data"
            menu = home / ".local/share/applications/biofeedback.desktop"
            for folder in (install, data, menu.parent):
                folder.mkdir(parents=True)
            marker = data / "only-fixture.txt"
            payload = "synthetic marker\n".encode()
            marker.write_bytes(payload)
            menu.write_text("synthetic shortcut")

            def run(mode, incoming):
                return subprocess.run(
                    ["bash", str(uninstall)], cwd=home, input=incoming,
                    env={"HOME":str(home), "PATH":"/usr/bin:/bin",
                         "LC_ALL":"C.UTF-8", "BIOFEEDBACK_REMOVE_DATA":mode},
                    capture_output=True, text=True, encoding="utf-8", timeout=5,
                )

            closed = run("1","")
            self.assertNotEqual(closed.returncode,0)
            self.assertIn("Wpisz dokładnie",closed.stdout)
            self.assertIn("Anulowano usuwanie danych.",closed.stderr)
            self.assertNotIn("Usunięto pliki aplikacji i dane",closed.stdout)
            self.assertEqual(marker.read_bytes(),payload)
            self.assertFalse(install.exists())
            self.assertFalse(menu.exists())

            retry = run("0","")
            self.assertEqual(retry.returncode,0,retry.stderr)
            self.assertIn("pozostawiono bez zmian",retry.stdout)
            self.assertEqual(marker.read_bytes(),payload)


if __name__ == "__main__":
    unittest.main()
