#!/usr/bin/env python3
"""A real terminal interrupt reaches the synthetic bundled program."""
import errno
import os
from pathlib import Path
import pty
import select
import shutil
import signal
import sys
import tempfile
import time
import unittest

LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"
PROGRAM = """import os, signal
def interrupted(signum, frame):
    os.write(1, b'fixture caught interrupt\\n')
    os._exit(37)
signal.signal(signal.SIGINT, interrupted)
signal.alarm(5)
os.write(1, f'ready {os.getpid()}\\n'.encode())
while True:
    signal.pause()
"""


class TerminalInterrupt(unittest.TestCase):
    def test_ctrl_c_reaches_the_program_through_the_launcher(self):
        for alias in (False, True):
            with self.subTest(alias=alias), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                bundle = root / "synthetic bundle"
                bundle.mkdir()
                launcher = bundle / "run.sh"
                shutil.copyfile(LAUNCHER, launcher)
                program = bundle / "biofeedback"
                program.write_text(f"#!{sys.executable}\n" + PROGRAM, encoding="utf-8")
                program.chmod(0o700)
                if alias:
                    shortcut = root / "shortcut"
                    shortcut.symlink_to(launcher.relative_to(root))
                    launcher = shortcut
                pid, fd = pty.fork()
                if pid == 0:
                    try:
                        os.chdir(root)
                        os.execve("/bin/bash", ["bash", str(launcher)], {
                            "HOME": work, "PATH": os.defpath, "TERM": "dumb",
                        })
                    finally:
                        os._exit(124)
                status = None
                output = b""
                try:
                    deadline = time.monotonic() + 3
                    sent = False
                    while time.monotonic() < deadline:
                        if not select.select([fd], [], [], max(0, deadline - time.monotonic()))[0]:
                            break
                        try:
                            chunk = os.read(fd, 4096)
                        except OSError as exc:
                            if exc.errno != errno.EIO:
                                raise
                            break
                        if not chunk:
                            break
                        output += chunk
                        if not sent and any(line == f"ready {pid}".encode()
                                            for line in output.splitlines()):
                            os.write(fd, b"\x03")
                            sent = True
                    self.assertTrue(sent, output)
                    self.assertIn(b"fixture caught interrupt", output)
                    while time.monotonic() < deadline:
                        waited, observed = os.waitpid(pid, os.WNOHANG)
                        if waited:
                            status = observed
                            break
                        time.sleep(0.01)
                    self.assertIsNotNone(status)
                    self.assertEqual(os.waitstatus_to_exitcode(status), 37)
                finally:
                    os.close(fd)
                    if status is None:
                        try:
                            os.killpg(pid, signal.SIGKILL)
                        except ProcessLookupError:
                            pass
                        os.waitpid(pid, 0)


if __name__ == "__main__":
    unittest.main()
