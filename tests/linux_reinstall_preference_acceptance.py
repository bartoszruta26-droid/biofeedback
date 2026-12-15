"""Ensure Linux bundle reinstall updates its own files, not external user data."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
LINUX = ROOT / "packaging/linux"


def main():
    with tempfile.TemporaryDirectory(prefix="biofeedback-reinstall-") as work:
        root = Path(work)
        home = root / "synthetic home"
        bundle = root / "synthetic bundle"
        home.mkdir()
        bundle.mkdir()
        for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
            shutil.copyfile(LINUX / name, bundle / name)
        executable = bundle / "biofeedback"
        executable.write_text("#!/bin/sh\nexit 0\n", encoding="utf-8")
        executable.chmod(0o755)
        utilities = root / "tools"
        utilities.mkdir()
        identity = utilities / "id"
        identity.write_text("#!/bin/sh\nprintf 'dialout\\n'\n", encoding="utf-8")
        identity.chmod(0o755)
        env = dict(os.environ, HOME=str(home), USER="fictional",
                   PATH=str(utilities) + os.pathsep + os.environ["PATH"])
        env.pop("BIOFEEDBACK_INSTALL_DIR", None)

        target = home / ".local/opt/biofeedback"
        external = home / ".local/share/biofeedback/data"
        external.mkdir(parents=True)
        preferences = external / "fixture-preference.txt"
        preferences.write_bytes(b"initial synthetic preference\n")
        payload = bundle / "fixture-build.txt"

        for version in (b"fixture v1\n", b"fixture v2\n"):
            payload.write_bytes(version)
            result = subprocess.run(["bash", str(bundle / "install.sh")], cwd=root,
                                    env=env, capture_output=True, timeout=15)
            assert result.returncode == 0, (result.returncode, result.stdout, result.stderr)
            assert (target / executable.name).read_bytes() == executable.read_bytes()
            assert os.access(target / executable.name, os.X_OK)
            assert (target / payload.name).read_bytes() == version
            if version == b"fixture v1\n":
                assert preferences.read_bytes() == b"initial synthetic preference\n"
                preferences.write_bytes(b"changed synthetic preference\n")

        assert preferences.read_bytes() == b"changed synthetic preference\n"
        assert os.access(target / "run.sh", os.X_OK)
        assert (home / ".local/share/applications/biofeedback.desktop").is_file()
    print("Two synthetic installs update bundle files and preserve the user fixture.")


if __name__ == "__main__":
    main()
