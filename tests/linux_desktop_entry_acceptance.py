#!/usr/bin/env python3
"""Check the local installer's Desktop Entry on a disposable Linux profile."""
from configparser import ConfigParser
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

packaging = Path(__file__).resolve().parents[1] / "packaging/linux"
with tempfile.TemporaryDirectory(prefix="biofeedback-desktop-entry-") as work:
    root = Path(work)
    bundle = root / "fake bundle"
    bundle.mkdir()
    for name in ("install.sh", "biofeedback.desktop.in", "run.sh", "uninstall.sh"):
        shutil.copyfile(packaging / name, bundle / name)
    # No compiled application is needed to validate a generated entry.
    (bundle / "biofeedback").write_text("not an executable\n", encoding="utf-8")
    decoy = root / "decoy"
    (decoy / bundle.name).mkdir(parents=True)
    for profile, suffix in (("plain-home", "standard"), ("synthetic home", "build test")):
        home = root / profile
        home.mkdir()
        target = home / ".local/opt/biofeedback" / suffix
        subprocess.run(["bash", str(Path(bundle.name) / "install.sh")], cwd=root,
                       env={"HOME": str(home), "PATH": "/usr/local/bin:/usr/bin:/bin",
                            "LC_ALL": "C", "CDPATH": str(decoy),
                            "BIOFEEDBACK_INSTALL_DIR": str(target)},
                       check=True, capture_output=True, text=True, timeout=15)
        entry = home / ".local/share/applications/biofeedback.desktop"
        parser = ConfigParser(interpolation=None)
        with entry.open(encoding="utf-8") as file:
            parser.read_file(file)
        desktop = parser["Desktop Entry"]
        wrapper = target.resolve() / "run.sh"
        assert desktop["Type"] == "Application"
        assert desktop["Exec"] == f'"{wrapper}"', "generated Exec path is not a single quoted path"
        assert desktop["Terminal"] == "false"
        assert wrapper.is_file() and wrapper.stat().st_mode & stat.S_IXUSR
print("Desktop Entry: simple and spaced install paths passed")
