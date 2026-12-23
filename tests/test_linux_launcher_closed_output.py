#!/usr/bin/env python3
"""Verify process semantics for an offline launcher used in a pipeline."""
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import unittest

LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


@unittest.skipUnless(os.name == "posix" and shutil.which("bash"), "Requires POSIX and Bash")
class LinuxLauncherClosedOutputTests(unittest.TestCase):
    def test_closed_consumer_preserves_the_child_sigpipe(self):
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            script = folder / "run.sh"
            shutil.copyfile(LAUNCHER, script)
            app = folder / "biofeedback"
            app.write_text(
                "#!" + sys.executable + "\n"
                "import os, signal\n"
                "signal.signal(signal.SIGPIPE, signal.SIG_DFL)\n"
                "if os.read(0, 1) != b'g': raise SystemExit(29)\n"
                "os.write(1, b'fixture output\\n')\n",
                encoding="utf-8",
            )
            app.chmod(0o700)
            env = {"HOME": str(folder), "PATH": "/usr/bin:/bin", "LC_ALL": "C"}
            args = ["bash", str(script)]
            control = subprocess.run(args, cwd=folder, env=env, input=b"g",
                                     capture_output=True, timeout=5)
            self.assertEqual((control.returncode, control.stdout, control.stderr),
                             (0, b"fixture output\n", b""))

            with subprocess.Popen(args, cwd=folder, env=env, stdin=subprocess.PIPE,
                                  stdout=subprocess.PIPE, stderr=subprocess.PIPE) as run:
                # Close the only consumer before allowing the stand-in to write.
                run.stdout.close()
                run.stdin.write(b"g")
                run.stdin.close()
                try:
                    status = run.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    run.kill()
                    run.wait()
                    self.fail("closed output fixture timed out")
                self.assertEqual(status, -signal.SIGPIPE)
                self.assertEqual(run.stderr.read(), b"")
