#!/usr/bin/env python3
"""A directly addressed TERM must reach the program, not a shell wrapper."""
import os
from pathlib import Path
import select
import shlex
import shutil
import signal
import subprocess
import sys
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
PROGRAM = r"""
import os
from pathlib import Path
import signal

def stop(*_):
    Path("fixture-stop.txt").write_text("synthetic application cleanup\n")
    raise SystemExit(23)

signal.signal(signal.SIGTERM, stop)
signal.alarm(5)
print(f"READY {os.getpid()}", flush=True)
while True:
    signal.pause()
"""


@unittest.skipUnless(os.name == "posix", "Requires POSIX process signals")
class DirectLauncherTerminationTests(unittest.TestCase):
    def test_direct_term_to_launcher_pid_runs_program_cleanup(self):
        bash = shutil.which("bash")
        if not bash:
            self.skipTest("Bash unavailable")
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            shutil.copyfile(ROOT / "packaging/linux/run.sh", folder / "run.sh")
            binary = folder / "biofeedback"
            # The bundled executable is entirely synthetic; no hardware or installed app.
            binary.write_text(f"#!/bin/sh\nexec {shlex.quote(sys.executable)} - \"$@\" <<'PY'\n"
                              + PROGRAM + "PY\n", encoding="utf-8")
            binary.chmod(0o700)
            with subprocess.Popen([bash, str(folder / "run.sh")],
                                  cwd=folder, stdout=subprocess.PIPE,
                                  stderr=subprocess.PIPE, start_new_session=True) as staged:
                try:
                    self.assertTrue(select.select([staged.stdout], [], [], 3)[0],
                                    "synthetic program did not become ready")
                    self.assertEqual(staged.stdout.readline().decode().strip(),
                                     f"READY {staged.pid}")
                    staged.send_signal(signal.SIGTERM)
                    _, stderr = staged.communicate(timeout=3)
                    self.assertEqual(staged.returncode, 23, stderr.decode(errors="replace"))
                    self.assertEqual(stderr, b"")
                    marker = folder / "fixture-stop.txt"
                    self.assertEqual(marker.read_text(), "synthetic application cleanup\n")
                finally:
                    if staged.poll() is None:
                        # Only the private session created above can be targeted here.
                        os.killpg(staged.pid, signal.SIGKILL)
                        staged.communicate(timeout=3)


if __name__ == "__main__":
    unittest.main()
