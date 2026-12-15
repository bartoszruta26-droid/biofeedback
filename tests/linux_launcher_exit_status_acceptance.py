#!/usr/bin/env python3
"""Offline: report the application's exit code and keep its output channels."""
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    launcher = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"
    with tempfile.TemporaryDirectory(prefix="biofeedback-launch-result-") as temp:
        root = Path(temp)
        bundle = root / "pakiet testowy"
        bundle.mkdir()
        shutil.copyfile(launcher, bundle / "run.sh")
        stub = bundle / "biofeedback"
        stub.write_text(
            "#!/bin/sh\nprintf '%s\\n' 'Wynik syntetyczny'\n"
            "printf '%s\\n' 'Diagnostyka syntetyczna' >&2\nexit \"$1\"\n",
            encoding="utf-8",
        )
        stub.chmod(0o700)
        env = {"HOME": str(root), "PATH": "/usr/bin:/bin", "LC_ALL": "C.UTF-8"}
        for status in (0, 37, 75):
            result = subprocess.run(
                ["bash", str(bundle / "run.sh"), str(status)],
                cwd=root, env=env, capture_output=True, text=True, timeout=5,
            )
            assert result.returncode == status, (status, result.returncode)
            assert result.stdout == "Wynik syntetyczny\n", result.stdout
            assert result.stderr == "Diagnostyka syntetyczna\n", result.stderr
    print("OK: three status codes; stdout and stderr kept separate")


if __name__ == "__main__":
    main()
