"""Synthetic launch checks; no installed application is invoked."""
from pathlib import Path
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class BundledProgramAcceptance(unittest.TestCase):
    def test_launcher_uses_only_the_program_next_to_it(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            bundle, caller, search = (root / name for name in ("test bundle", "caller", "search"))
            for folder in (bundle, caller, search):
                folder.mkdir()
            wrapper = bundle / "run.sh"
            wrapper.write_bytes(SOURCE.read_bytes())

            def stub(at, word, code):
                at.write_text(f"#!/bin/sh\nprintf '%s\\n' '{word}'\nexit {code}\n", encoding="utf-8")
                at.chmod(0o700)

            stub(caller / "biofeedback", "fictional caller program", 31)
            stub(search / "biofeedback", "fictional PATH program", 32)
            env = {"HOME": str(root), "PATH": str(search) + ":/usr/bin:/bin", "LC_ALL": "C"}

            def launch():
                return subprocess.run(["bash", "../test bundle/run.sh"], cwd=caller, env=env,
                                      capture_output=True, text=True, timeout=5, check=False)

            absent = launch()
            self.assertEqual(absent.returncode, 127, absent)
            self.assertEqual(absent.stdout, "")
            self.assertEqual(absent.stderr, "Biofeedback: nie znaleziono programu w katalogu pakietu.\n")
            stub(bundle / "biofeedback", "fictional bundled program", 7)
            ready = launch()
            self.assertEqual((ready.returncode, ready.stdout, ready.stderr),
                             (7, "fictional bundled program\n", ""))
