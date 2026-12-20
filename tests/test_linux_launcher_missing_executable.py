"""A failed local launch must not look like the application ran."""
from pathlib import Path
import os
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

SOURCE=Path(__file__).resolve().parents[1]/"packaging/linux/run.sh"


class LocalLaunchFailure(unittest.TestCase):
    def test_missing_and_nonexecutable_program_do_not_report_success(self):
        with TemporaryDirectory() as directory:
            root=Path(directory)
            bundle=root/"fixture bundle"
            bundle.mkdir()
            wrapper=bundle/"run.sh"
            shutil.copyfile(SOURCE,wrapper)
            program=bundle/"biofeedback"
            env=dict(os.environ,HOME=str(root),LANG="C",LC_ALL="C")
            def run():
                return subprocess.run(["bash",str(wrapper)],cwd=root,env=env,
                                      capture_output=True,text=True,timeout=5)
            missing=run()
            self.assertEqual(missing.returncode,127,missing)
            self.assertEqual(missing.stdout,"")
            self.assertEqual(missing.stderr, "Biofeedback: nie znaleziono programu w katalogu pakietu.\n")
            program.write_text("#!/bin/sh\nprintf 'FIXTURE STARTED\\n'\n",encoding="utf-8")
            program.chmod(0o600)
            denied=run()
            self.assertEqual(denied.returncode,126,denied)
            self.assertEqual(denied.stdout,"")
            self.assertEqual(denied.stderr, "Biofeedback: programu w katalogu pakietu nie można uruchomić.\n")
            program.chmod(0o700)
            ready=run()
            self.assertEqual((ready.returncode,ready.stdout,ready.stderr),
                             (0,"FIXTURE STARTED\n",""))

    def test_failed_exec_is_distinct_from_a_program_returning_127(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            wrapper = root / "run.sh"
            shutil.copyfile(SOURCE, wrapper)
            program = root / "biofeedback"
            env = {"HOME": str(root), "PATH": "/usr/bin:/bin", "LC_ALL": "C"}
            def run():
                return subprocess.run(["bash", str(wrapper)], cwd=root, env=env,
                                      capture_output=True, text=True, timeout=5)

            program.write_text(f"#!{root}/missing-interpreter\n", encoding="utf-8")
            program.chmod(0o700)
            failed = run()
            self.assertEqual(failed.returncode, 127, failed)
            self.assertEqual(failed.stdout, "")
            self.assertIn("Biofeedback: programu w katalogu pakietu nie można uruchomić.", failed.stderr)

            program.write_text("#!/bin/sh\nprintf 'fixture started\\n'\nexit 127\n", encoding="utf-8")
            started = run()
            self.assertEqual((started.returncode, started.stdout, started.stderr), (127, "fixture started\n", ""))

    def test_executable_directory_is_not_treated_as_the_bundled_program(self):
        with TemporaryDirectory() as directory:
            root = Path(directory)
            wrapper = root / "run.sh"
            shutil.copyfile(SOURCE, wrapper)
            program = root / "biofeedback"
            program.mkdir(mode=0o700)
            env = {"HOME": str(root), "PATH": "/usr/bin:/bin", "LC_ALL": "C"}

            def run():
                return subprocess.run(
                    ["bash", str(wrapper)], cwd=root, env=env,
                    capture_output=True, text=True, timeout=5,
                )

            self.assertTrue(os.access(program, os.X_OK), "fixture directory must be searchable")
            failed = run()
            self.assertEqual(failed.returncode, 126, failed)
            self.assertEqual(failed.stdout, "")
            self.assertEqual(
                failed.stderr,
                "Biofeedback: programu w katalogu pakietu nie można uruchomić.\n",
            )
            self.assertTrue(program.is_dir())

            program.rmdir()
            program.write_text("#!/bin/sh\nprintf 'fixture ready\\n'\n", encoding="utf-8")
            program.chmod(0o700)
            ready = run()
            self.assertEqual((ready.returncode, ready.stdout, ready.stderr), (0, "fixture ready\n", ""))
