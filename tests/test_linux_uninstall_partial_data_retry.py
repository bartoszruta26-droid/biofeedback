"""A failed, partial removal must not carry consent into another invocation."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


SCRIPT = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
CONFIRMATION = "USUŃ DANE POMIAROWE\n"


class UninstallPartialDataRetryTest(unittest.TestCase):
    def test_partial_removal_requires_fresh_confirmation(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-fixture-") as work:
            home = Path(work).resolve()
            data_dir = home / ".local/share/biofeedback/data"
            removed = data_dir / "removed"
            retained = data_dir / "retained"
            neighbor = data_dir.with_name("settings")
            bin_dir = home / "bin"
            data_dir.mkdir(parents=True)
            bin_dir.mkdir()
            for probe in (removed, retained, neighbor):
                probe.write_bytes(b"synthetic fixture")
            trace = home / "attempts"
            fail = home / "fail-first"
            fail.touch()
            fake_rm = bin_dir / "rm"
            fake_rm.write_text(
                '#!/bin/bash\n'
                'target=${!#}\n'
                'if [[ "$target" == "$FIXTURE_SHORTCUT" && "$*" == "-f -- $FIXTURE_SHORTCUT" ]]; then exit 0; fi\n'
                'if [[ "$#" != 3 || "$1" != "-rf" || "$2" != "--" || "$target" != "$FIXTURE_DATA" ]]; then exit 99; fi\n'
                'printf "attempt\\n" >> "$FIXTURE_TRACE"\n'
                'if [[ -e "$FIXTURE_FAIL" ]]; then\n'
                '  unlink -- "$FIXTURE_DATA/removed" || exit 98\n'
                '  exit 23\n'
                'fi\n'
                'unlink -- "$FIXTURE_DATA/retained" && rmdir -- "$FIXTURE_DATA"\n',
                encoding="utf-8",
            )
            fake_rm.chmod(0o700)
            env = {
                "HOME": str(home), "PATH": f"{bin_dir}:{os.defpath}", "LC_ALL": "C",
                "BIOFEEDBACK_REMOVE_DATA": "1", "FIXTURE_DATA": str(data_dir),
                "FIXTURE_SHORTCUT": str(home / ".local/share/applications/biofeedback.desktop"),
                "FIXTURE_TRACE": str(trace), "FIXTURE_FAIL": str(fail),
            }

            def run(reply):
                return subprocess.run(
                    ["bash", str(SCRIPT)], cwd=home, env=env, input=reply,
                    capture_output=True, encoding="utf-8", timeout=5,
                )

            failed = run(CONFIRMATION)
            self.assertEqual(failed.returncode, 23, failed)
            self.assertIn("Część plików mogła już zostać usunięta", failed.stderr)
            self.assertNotIn("Usunięto", failed.stdout)
            self.assertFalse(removed.exists())
            self.assertEqual(retained.read_bytes(), b"synthetic fixture")
            self.assertEqual(trace.read_bytes(), b"attempt\n")

            fail.unlink()
            declined = run("")
            self.assertEqual(declined.returncode, 1, declined)
            self.assertIn("Anulowano usuwanie danych", declined.stderr)
            self.assertEqual(retained.read_bytes(), b"synthetic fixture")
            self.assertEqual(trace.read_bytes(), b"attempt\n")

            retried = run(CONFIRMATION)
            self.assertEqual(retried.returncode, 0, retried)
            self.assertIn("Usunięto pliki aplikacji i dane Biofeedback", retried.stdout)
            self.assertFalse(data_dir.exists())
            self.assertEqual(neighbor.read_bytes(), b"synthetic fixture")
            self.assertEqual(trace.read_bytes(), b"attempt\nattempt\n")
