#!/usr/bin/env python3
"""Verify literal separator characters in the local installer's Desktop Entry."""
from configparser import ConfigParser
from pathlib import Path
import shutil
import subprocess
import tempfile

packaging = Path(__file__).resolve().parents[1] / "packaging/linux"
with tempfile.TemporaryDirectory(prefix="biofeedback-literal-path-") as work:
    root = Path(work)
    bundle = root / "synthetic bundle"
    bundle.mkdir()
    for name in ("install.sh", "biofeedback.desktop.in", "run.sh", "uninstall.sh"):
        shutil.copyfile(packaging / name, bundle / name)

    for index, suffix in enumerate(("build & test", "build | test", "build & pipe | test")):
        home = root / f"home-{index}"
        home.mkdir()
        target = home / ".local/opt/biofeedback" / suffix
        subprocess.run(["bash", str(bundle / "install.sh")], cwd=root,
                       env={"HOME": str(home), "PATH": "/usr/local/bin:/usr/bin:/bin",
                            "LC_ALL": "C", "BIOFEEDBACK_INSTALL_DIR": str(target)},
                       check=True, capture_output=True, text=True, timeout=15)
        entry = home / ".local/share/applications/biofeedback.desktop"
        parser = ConfigParser(interpolation=None)
        with entry.open(encoding="utf-8") as file:
            parser.read_file(file)
        expected = f'"{target.resolve() / "run.sh"}"'
        assert parser["Desktop Entry"]["Exec"] == expected, f"literal path changed for {suffix!r}"
        assert (target / "run.sh").is_file()
print("Desktop Entry: three literal separator paths passed")
