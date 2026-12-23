"""Check both opt-in data removal and default retention with synthetic files."""
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
CONFIRMATION = "USUŃ DANE POMIAROWE\n".encode()


class UninstallDataScopeTests(unittest.TestCase):
    def check_mode(self, flag=None):
        remove_data = flag == "1"
        with tempfile.TemporaryDirectory(prefix="biofeedback-uninstall-") as directory:
            home = Path(directory).resolve()
            program = home / ".local/opt/biofeedback/biofeedback"
            desktop = home / ".local/share/applications/biofeedback.desktop"
            other_desktop = desktop.with_name("unrelated.desktop")
            data = home / ".local/share/biofeedback/data/fixture.txt"
            sibling = data.parent.with_name("settings.txt")
            markers = {
                program: b"mock program", desktop: b"mock shortcut",
                other_desktop: b"other shortcut", data: b"fictional fixture",
                sibling: b"preferences",
            }
            for path, content in markers.items():
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(content)
            env = {"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C"}
            if flag is not None:
                env["BIOFEEDBACK_REMOVE_DATA"] = flag
            result = subprocess.run(
                ["bash", str(SCRIPT)], input=CONFIRMATION, capture_output=True,
                env=env, cwd=home, timeout=5,
            )
            self.assertEqual(result.returncode, 0, result)
            self.assertEqual(result.stderr, b"")
            self.assertFalse(program.parent.exists())
            self.assertFalse(desktop.exists())
            self.assertEqual(sibling.read_bytes(), markers[sibling])
            self.assertEqual(other_desktop.read_bytes(), markers[other_desktop])
            if remove_data:
                self.assertIn(b"Usuni", result.stdout)
                self.assertIn(b"pliki aplikacji i dane Biofeedback.", result.stdout)
                self.assertFalse(data.parent.exists())
            else:
                self.assertIn(b"Dane pacjent", result.stdout)
                self.assertNotIn(b"Wpisz", result.stdout)
                self.assertEqual(data.read_bytes(), markers[data])

    def test_exact_confirmation_removes_fixture_only_when_opted_in(self):
        self.check_mode("1")

    def test_default_preserves_fixture_even_with_confirmation_on_stdin(self):
        self.check_mode()

    def test_other_truthy_flags_never_opt_in_even_with_confirmation(self):
        for flag in ("yes", "true", "01", " 1", "1 "):
            with self.subTest(flag=flag):
                self.check_mode(flag)


if __name__ == "__main__":
    unittest.main()
