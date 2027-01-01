"""Verify strict opt-in against a temporary synthetic home only."""
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class UninstallOptInSpelling(unittest.TestCase):
    def test_non_exact_opt_in_preserves_fixture_even_with_confirmation(self):
        for token in ("01", "true", "1 "):
            with self.subTest(token=token), tempfile.TemporaryDirectory() as directory:
                home = Path(directory).resolve()
                app = home / ".local/opt/biofeedback"
                shortcut = home / ".local/share/applications/biofeedback.desktop"
                data = home / ".local/share/biofeedback/data/synthetic.txt"
                markers = {app / "fixture": b"program", shortcut: b"shortcut", data: b"keep"}
                for path, content in markers.items():
                    path.parent.mkdir(parents=True, exist_ok=True)
                    path.write_bytes(content)
                run = subprocess.run(
                    ["/bin/bash", str(SCRIPT)],
                    input="USUŃ DANE POMIAROWE\n".encode("utf-8"),
                    env={"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C",
                         "BIOFEEDBACK_REMOVE_DATA": token},
                    cwd=home, capture_output=True, timeout=5,
                )
                self.assertEqual(run.returncode, 0, run.stderr)
                self.assertFalse(app.exists())
                self.assertFalse(shortcut.exists())
                self.assertIn(b"pozostawiono bez zmian", run.stdout)
                self.assertEqual(data.read_bytes(), b"keep")
