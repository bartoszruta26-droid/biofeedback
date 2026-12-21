"""Repeated default uninstalls keep the same disposable local data intact."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class RepeatDefaultUninstallTests(unittest.TestCase):
    def test_second_default_run_is_noop_for_disposable_local_data(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-uninstall-repeat-") as directory:
            home = Path(directory).resolve()
            program = home / ".local/opt/biofeedback/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            data = home / ".local/share/biofeedback/data/fixture.txt"
            fixture = b"synthetic data\r\n"
            for path, content in ((program, b"fixture program"), (shortcut, b"fixture shortcut"),
                                  (data, fixture)):
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(content)
            original = data.stat()
            env = {"HOME": str(home), "PATH": os.defpath}
            for run in (1, 2):
                with self.subTest(run=run):
                    result = subprocess.run(
                        ["bash", str(SCRIPT)], cwd=home, env=env, stdin=subprocess.DEVNULL,
                        capture_output=True, encoding="utf-8", timeout=5,
                    )
                    self.assertEqual((result.returncode, result.stderr), (0, ""))
                    self.assertEqual(result.stdout.strip(),
                                     "Usunięto pliki aplikacji. Dane pacjentów pozostawiono bez zmian.")
                    self.assertFalse(program.parent.exists())
                    self.assertFalse(shortcut.exists())
                    self.assertEqual(data.read_bytes(), fixture)
                    kept = data.stat()
                    self.assertEqual((kept.st_ino, kept.st_mtime_ns),
                                     (original.st_ino, original.st_mtime_ns))


if __name__ == "__main__":
    unittest.main()
