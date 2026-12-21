#!/usr/bin/env python3
"""Check explicit retry after partial cleanup, with a disposable HOME."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"


class PartialCleanupRetryTest(unittest.TestCase):
    def test_partial_cleanup_requires_fresh_confirmation(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            home, fake_bin = root / "home", root / "bin"
            install = home / ".local/opt/biofeedback"
            data = home / ".local/share/biofeedback/data"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            for folder in (install, data, shortcut.parent, fake_bin):
                folder.mkdir(parents=True)
            shortcut.write_text("fixture shortcut", encoding="utf-8")
            (data / "first").write_bytes(b"fixture 1")
            (data / "second").write_bytes(b"fixture 2")
            sentinel = data.parent / "outside.txt"
            sentinel.write_bytes(b"keep")
            log = root / "rm.calls"
            log.touch()
            fake_rm = fake_bin / "rm"
            fake_rm.write_text(
                '#!/bin/bash\nset -eu\n'
                'target="${@: -1}"\n'
                'printf "%s\\n" "$target" >> "$FIXTURE_LOG"\n'
                'case "$target" in\n'
                '  "$FIXTURE_INSTALL") rmdir -- "$target" ;;\n'
                '  "$FIXTURE_SHORTCUT") /bin/rm -f -- "$target" ;;\n'
                '  "$FIXTURE_DATA")\n'
                '    if [[ -f "$target/first" ]]; then /bin/rm -- "$target/first"; exit 23; fi\n'
                '    /bin/rm -- "$target/second"; rmdir -- "$target" ;;\n'
                '  *) exit 88 ;;\n'
                'esac\n',
                encoding="utf-8",
            )
            fake_rm.chmod(0o700)
            env = dict(os.environ, HOME=str(home), PATH=f"{fake_bin}:/usr/bin:/bin",
                       BIOFEEDBACK_INSTALL_DIR=str(install), BIOFEEDBACK_DATA_DIR=str(data),
                       BIOFEEDBACK_REMOVE_DATA="1", FIXTURE_LOG=str(log),
                       FIXTURE_INSTALL=str(install), FIXTURE_DATA=str(data),
                       FIXTURE_SHORTCUT=str(shortcut))

            def run(reply):
                return subprocess.run(["bash", str(SCRIPT)], cwd=root, env=env, input=reply,
                                      capture_output=True, encoding="utf-8", timeout=10)

            first = run("USUŃ DANE POMIAROWE\n")
            self.assertEqual(first.returncode, 23)
            self.assertIn("Część plików mogła już zostać usunięta.", first.stderr)
            self.assertFalse(install.exists())
            self.assertFalse(shortcut.exists())
            self.assertFalse((data / "first").exists())
            self.assertEqual((data / "second").read_bytes(), b"fixture 2")

            rejected = run("nie\n")
            self.assertEqual(rejected.returncode, 1)
            self.assertIn("Anulowano usuwanie danych.", rejected.stdout)
            self.assertEqual((data / "second").read_bytes(), b"fixture 2")
            self.assertEqual(log.read_text().splitlines().count(str(data)), 1)

            retried = run("USUŃ DANE POMIAROWE\n")
            self.assertEqual(retried.returncode, 0, retried.stderr)
            self.assertIn("Usunięto pliki aplikacji i dane Biofeedback.", retried.stdout)
            self.assertFalse(data.exists())
            self.assertEqual(log.read_text().splitlines().count(str(data)), 2)
            self.assertEqual(sentinel.read_bytes(), b"keep")


if __name__ == "__main__":
    unittest.main()
