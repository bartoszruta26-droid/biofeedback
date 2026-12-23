"""Run the compiled profile readback regression in its own empty directory."""
from pathlib import Path
import subprocess
import sys
import tempfile


def main():
    if len(sys.argv) != 2:
        print("Usage: run_calibration_readback_regression.py TEST_EXECUTABLE", file=sys.stderr)
        return 2
    executable = Path(sys.argv[1]).resolve(strict=True)
    with tempfile.TemporaryDirectory(prefix="biofeedback-calibration-readback-") as directory:
        return subprocess.run([str(executable), directory], cwd=directory,
                              timeout=15, check=False).returncode


if __name__ == "__main__":
    sys.exit(main())
