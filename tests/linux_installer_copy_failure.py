#!/usr/bin/env python3
"""Test that an interrupted synthetic copy cannot be reported as installation."""
from pathlib import Path
import shutil
import subprocess
import tempfile

scripts = Path(__file__).resolve().parents[1] / "packaging/linux"
with tempfile.TemporaryDirectory(prefix="biofeedback-copy-test-") as work:
    root = Path(work)
    bundle, home, bin_dir = (root / name for name in ("bundle", "home", "bin"))
    for directory in (bundle, home, bin_dir):
        directory.mkdir()
    for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
        shutil.copyfile(scripts / name, bundle / name)
    (bundle / "biofeedback").write_text("synthetic payload", encoding="utf-8")
    cp = bin_dir / "cp"
    cp.write_text("#!/bin/sh\nprintf 'synthetic copy refusal\\n' >&2\nexit 73\n", encoding="utf-8")
    cp.chmod(0o700)
    env = {"HOME": str(home), "PATH": f"{bin_dir}:/usr/bin:/bin", "LC_ALL": "C"}
    target = home / ".local/opt/biofeedback"
    target.mkdir(parents=True)
    for name in ("run.sh", "uninstall.sh"):
        (target / name).write_text("synthetic previous copy", encoding="utf-8")
    shortcut = home / ".local/share/applications/biofeedback.desktop"
    shortcut.parent.mkdir(parents=True)
    shortcut.write_bytes(b"synthetic previous shortcut")
    run = subprocess.run(["bash", str(bundle / "install.sh")], cwd=root, env=env,
                         capture_output=True, text=True, timeout=10)
    assert run.returncode == 73, (run.returncode, run.stdout, run.stderr)
    assert "synthetic copy refusal" in run.stderr
    assert "Zainstalowano Biofeedback" not in run.stdout
    assert shortcut.read_bytes() == b"synthetic previous shortcut"
print("copy refusal is propagated and the old synthetic launcher is unchanged")
