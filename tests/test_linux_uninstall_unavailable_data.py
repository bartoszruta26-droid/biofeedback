#!/usr/bin/env python3
"""Offline checks when the optional data folder is not a directory."""
import subprocess
import tempfile
from pathlib import Path

script = Path(__file__).resolve().parents[1] / "packaging/linux/uninstall.sh"
for condition in ("absent", "ordinary-file"):
    with tempfile.TemporaryDirectory(prefix="bf-optional-data-") as temp:
        home = Path(temp) / "home"
        install = home / ".local/opt/biofeedback"
        install.mkdir(parents=True)
        (install / "marker").write_bytes(b"synthetic install")
        shortcut = home / ".local/share/applications/biofeedback.desktop"
        shortcut.parent.mkdir(parents=True)
        shortcut.write_bytes(b"synthetic shortcut")
        data = home / ".local/share/biofeedback/data"
        data.parent.mkdir(parents=True)
        sibling = data.with_name("unrelated.txt")
        sibling.write_bytes(b"untouched fixture")
        if condition == "ordinary-file":
            data.write_bytes(b"not a directory")
        result = subprocess.run(
            ["bash", str(script)],
            env={"HOME": str(home), "PATH": "/usr/bin:/bin", "BIOFEEDBACK_REMOVE_DATA": "1"},
            cwd=home, input="USUŃ DANE POMIAROWE\n", encoding="utf-8",
            capture_output=True, timeout=5, check=False,
        )
        assert result.returncode == 1, (condition, result)
        assert "Dane nie zostały usunięte:" in result.stderr, result
        assert "Wpisz dokładnie" not in result.stdout, result
        assert not install.exists() and not shortcut.exists()
        assert sibling.read_bytes() == b"untouched fixture"
        if condition == "ordinary-file":
            assert data.read_bytes() == b"not a directory"
        else:
            assert not data.exists()
        print(condition, "correctly reported, unrelated file preserved")
