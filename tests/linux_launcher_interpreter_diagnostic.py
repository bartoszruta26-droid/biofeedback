#!/usr/bin/env python3
"""Distinguish a failed exec from the same status of a running program."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"
DIAGNOSTIC = "Biofeedback: programu w katalogu pakietu nie można uruchomić."


class LauncherInterpreterDiagnosticTest(unittest.TestCase):
    def test_missing_interpreter_and_application_status_127_are_distinct(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-exec-") as work:
            root = Path(work)
            bundle, caller = root / "bundle", root / "caller"
            bundle.mkdir()
            caller.mkdir()
            launcher = bundle / "run.sh"
            shutil.copyfile(WRAPPER, launcher)
            program = bundle / "biofeedback"
            decoy = caller / "biofeedback"
            decoy.write_text("#!/bin/sh\nprintf 'wrong program\\n'\n", encoding="utf-8")
            decoy.chmod(0o700)
            program.write_text(f"#!{root / 'absent-interpreter'}\n", encoding="utf-8")
            program.chmod(0o700)
            env = {"HOME": str(root), "PATH": f"{caller}:/usr/bin:/bin", "LC_ALL": "C"}

            def run():
                return subprocess.run(
                    ["bash", str(launcher)], cwd=caller, env=env, encoding="utf-8",
                    capture_output=True, timeout=5,
                )

            failed = run()
            self.assertEqual(failed.returncode, 127)
            self.assertEqual(failed.stdout, "")
            self.assertIn(DIAGNOSTIC, failed.stderr.splitlines())

            program.write_text(
                "#!/bin/sh\nprintf 'program reached\\n'\nprintf 'fixture stderr\\n' >&2\nexit 127\n",
                encoding="utf-8",
            )
            completed = run()
            self.assertEqual(completed.returncode, 127)
            self.assertEqual(completed.stdout, "program reached\n")
            self.assertEqual(completed.stderr, "fixture stderr\n")


if __name__ == "__main__":
    unittest.main()
