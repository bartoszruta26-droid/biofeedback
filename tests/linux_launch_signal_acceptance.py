#!/usr/bin/env python3
"""Check that the Linux launcher keeps the caller's PID for termination."""
import os
from pathlib import Path
import select
import shutil
import signal
import subprocess
import sys
import tempfile

STUB = """import os
import signal
signal.alarm(5)
print(os.getpid(), flush=True)
signal.pause()
"""

def main():
    wrapper = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"
    with tempfile.TemporaryDirectory(prefix="biofeedback-launch-signal-") as work:
        home = Path(work)
        bundle = home / "bundle with spaces"
        bundle.mkdir()
        launcher = bundle / "run.sh"
        shutil.copyfile(wrapper, launcher)
        fake = bundle / "biofeedback"
        fake.write_text(f"#!{sys.executable}\n" + STUB, encoding="utf-8")
        fake.chmod(0o700)
        with subprocess.Popen(
            ["bash", str(launcher)],
            cwd=home,
            env={"HOME": work, "PATH": os.defpath},
            stdout=subprocess.PIPE,
            stderr=subprocess.PIPE,
            text=True,
        ) as proc:
            try:
                ready, _, _ = select.select([proc.stdout], [], [], 3)
                assert ready, "synthetic executable did not report its PID"
                observed = proc.stdout.readline().strip()
                assert observed == str(proc.pid), (observed, proc.pid)
                proc.terminate()
                assert proc.wait(timeout=3) == -signal.SIGTERM
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=3)
    print("Launcher PID matched; synthetic executable terminated with SIGTERM.")

if __name__ == "__main__":
    main()
