#!/usr/bin/env python3
"""Check that the bundle wins over a shell directory preference."""

import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


@unittest.skipUnless(os.name == "posix" and shutil.which("bash"), "Requires POSIX and Bash")
class LinuxLauncherShellDirectoryPreferenceTests(unittest.TestCase):
    def test_relative_launcher_ignores_shell_directory_search_path(self):
        with tempfile.TemporaryDirectory() as work:
            root = Path(work).resolve()
            caller, unrelated = root / "caller", root / "other-project"
            bundle = caller / "pakiet"
            empty = unrelated / "pakiet"
            bundle.mkdir(parents=True)
            empty.mkdir(parents=True)
            script = bundle / "run.sh"
            shutil.copyfile(LAUNCHER, script)
            fixture = bundle / "biofeedback"
            fixture.write_text("#!/bin/sh\nprintf '%s\\n' \"$PWD\" \"$1\"\n", encoding="utf-8")
            fixture.chmod(0o700)

            for cdpath in ("", str(unrelated)):
                with self.subTest(cdpath=cdpath):
                    run = subprocess.run(
                        ["bash", "pakiet/run.sh", "Fikcyjna próba"], cwd=caller,
                        env={"HOME": str(root), "PATH": os.defpath, "LC_ALL": "C.UTF-8",
                             "CDPATH": cdpath},
                        capture_output=True, encoding="utf-8", timeout=5,
                    )
                    self.assertEqual(run.returncode, 0, run.stderr)
                    self.assertEqual(run.stdout.splitlines(), [str(bundle), "Fikcyjna próba"])
                    self.assertEqual(run.stderr, "")
            self.assertEqual(list(empty.iterdir()), [])


if __name__ == "__main__":
    unittest.main()
