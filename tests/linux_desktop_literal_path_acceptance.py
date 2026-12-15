"""Verify the installer writes literal bundle paths into a synthetic desktop entry."""
import os
from pathlib import Path
import subprocess
import tempfile


INSTALLER = Path(__file__).resolve().parents[1] / "packaging/linux/install.sh"
TEMPLATE = INSTALLER.with_name("biofeedback.desktop.in")


def main():
    with tempfile.TemporaryDirectory(prefix="biofeedback-desktop-path-") as work:
        root = Path(work)
        bundle = root / "bundle"
        bundle.mkdir()
        (bundle / "install.sh").write_bytes(INSTALLER.read_bytes())
        (bundle / TEMPLATE.name).write_bytes(TEMPLATE.read_bytes())
        for name in ("run.sh", "uninstall.sh", "biofeedback"):
            (bundle / name).write_bytes(b"synthetic file, do not launch\n")
        for i, leaf in enumerate(("ordinary folder", "Próba A & B", "Próba A | B", "Próba & | kombinacja")):
            home = root / ("home-" + str(i))
            home.mkdir()
            target = home / ".local/opt/biofeedback" / leaf
            env = dict(os.environ, HOME=str(home), BIOFEEDBACK_INSTALL_DIR=str(target))
            result = subprocess.run(["bash", str(bundle / "install.sh")], cwd=root,
                                    env=env, capture_output=True, timeout=15)
            assert result.returncode == 0, (leaf, result.returncode, result.stderr)
            desktop = home / ".local/share/applications/biofeedback.desktop"
            lines = desktop.read_text(encoding="utf-8").splitlines()
            assert [line for line in lines if line.startswith("Exec=")] == [
                'Exec="' + str(target / "run.sh") + '"'
            ], leaf
            assert (target / "run.sh").is_file(), leaf
            assert "@INSTALL_DIR@" not in desktop.read_text(encoding="utf-8"), leaf
    print("4 synthetic installs produced the expected literal desktop path.")


if __name__ == "__main__":
    main()
