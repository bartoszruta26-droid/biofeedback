#!/usr/bin/env python3
"""Exercise the installed Linux Desktop Entry with GLib and a fake executable."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import time


def verify_entry(gio, installation_name):
    scripts = Path(__file__).resolve().parents[1] / "packaging/linux"
    with tempfile.TemporaryDirectory(prefix="biofeedback-gio-") as work:
        root = Path(work)
        bundle = root / "synthetic bundle"
        home = root / "synthetic home"
        bundle.mkdir()
        home.mkdir()
        target = home / ".local/opt/biofeedback" / installation_name
        marker = home / "launch.json"
        for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
            shutil.copyfile(scripts / name, bundle / name)
        fake = bundle / "biofeedback"
        fake.write_text(
            "#!/usr/bin/env python3\n"
            "import json, os, sys\n"
            "from pathlib import Path\n"
            "marker = Path(os.environ['BIOFEEDBACK_TEST_LAUNCH_MARKER'])\n"
            "temp = marker.with_suffix('.tmp')\n"
            "temp.write_text(json.dumps({'cwd': str(Path.cwd()), 'args': sys.argv[1:]}))\n"
            "temp.replace(marker)\n",
            encoding="utf-8",
        )
        fake.chmod(0o700)
        env = {
            "HOME": str(home),
            "PATH": "/usr/local/bin:/usr/bin:/bin",
            "LC_ALL": "C",
            "XDG_DATA_HOME": str(home / ".local/share"),
            "BIOFEEDBACK_INSTALL_DIR": str(target),
            "BIOFEEDBACK_TEST_LAUNCH_MARKER": str(marker),
        }
        subprocess.run(["bash", str(bundle / "install.sh")], cwd=root,
                       env=env, check=True, capture_output=True, timeout=15)
        entry = home / ".local/share/applications/biofeedback.desktop"
        launched = subprocess.run([gio, "launch", str(entry)], cwd=root, env=env,
                                  capture_output=True, text=True, timeout=15)
        assert launched.returncode == 0, f"GLib rejected the installed entry: {launched.stderr}"
        deadline = time.monotonic() + 5
        while not marker.is_file() and time.monotonic() < deadline:
            time.sleep(0.02)
        assert marker.is_file(), "the installed entry did not start the fake executable"
        assert json.loads(marker.read_text(encoding="utf-8")) == {
            "cwd": str(target.resolve()), "args": [],
        }, "the shortcut must invoke the installed binary in its own directory"


def main():
    gio = shutil.which("gio")
    if gio is None:
        raise SystemExit("SKIP: this acceptance check requires GLib's gio executable")
    for name in ("spaced installation", "Łódź – zestaw próbny"):
        verify_entry(gio, name)
        print(f"GLib launched the installed Desktop Entry: {name}")


if __name__ == "__main__":
    main()
