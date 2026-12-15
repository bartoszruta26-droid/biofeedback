#!/usr/bin/env python3
"""A failed launcher write must not report a successful synthetic install."""
from pathlib import Path
import shutil
import subprocess
import tempfile

scripts = Path(__file__).resolve().parents[1] / "packaging/linux"
with tempfile.TemporaryDirectory(prefix="biofeedback-shortcut-failure-") as work:
    root = Path(work)
    bundle = root / "bundle"
    bundle.mkdir()
    for file in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
        shutil.copyfile(scripts / file, bundle / file)
    (bundle / "biofeedback").write_bytes(b"synthetic payload, never execute")
    for blocked in (False, True):
        home = root / ("blocked" if blocked else "control")
        shortcut = home / ".local/share/applications/biofeedback.desktop"
        marker = shortcut / "preexisting"
        if blocked:
            shortcut.mkdir(parents=True)
            marker.write_bytes(b"keep")
        else:
            home.mkdir()
        env = {"HOME": str(home), "PATH": "/usr/bin:/bin", "LC_ALL": "C"}
        run = subprocess.run(["bash", str(bundle / "install.sh")], cwd=root, env=env,
                             capture_output=True, text=True, timeout=10)
        if blocked:
            assert run.returncode != 0, (run.stdout, run.stderr)
            assert "Zainstalowano Biofeedback" not in run.stdout
            assert "biofeedback.desktop" in run.stderr
            assert marker.read_bytes() == b"keep"
        else:
            assert run.returncode == 0, run.stderr
            assert "Zainstalowano Biofeedback" in run.stdout
            assert shortcut.is_file()
print("Shortcut write failure is visible and not reported as success")
