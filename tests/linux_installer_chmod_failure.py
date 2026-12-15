#!/usr/bin/env python3
"""An installer failure after copying must not overwrite the desktop shortcut."""
from pathlib import Path
import shutil
import subprocess
import tempfile


def main():
    scripts = Path(__file__).resolve().parents[1] / "packaging/linux"
    with tempfile.TemporaryDirectory(prefix="biofeedback-chmod-fixture-") as directory:
        root = Path(directory)
        bundle = root / "bundle"
        bundle.mkdir()
        for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
            shutil.copyfile(scripts / name, bundle / name)
        data = b"fictional program; never execute"
        (bundle / "biofeedback").write_bytes(data)
        tool_dir = root / "tools"
        tool_dir.mkdir()
        identity = tool_dir / "id"
        identity.write_text('#!/bin/sh\nprintf "dialout\\\\n"\n', encoding="utf-8")
        identity.chmod(0o700)
        for fail in (False, True):
            home = root / ("refused" if fail else "control")
            install = home / ".local/opt/biofeedback"
            shortcut = home / ".local/share/applications/biofeedback.desktop"
            shortcut.parent.mkdir(parents=True)
            previous = b"previous synthetic launcher"
            shortcut.write_bytes(previous)
            marker = root / "chmod.args"
            chmod = tool_dir / "chmod"
            chmod.write_text(
                '#!/bin/sh\nprintf "%s\\n" "$@" > "$FIXTURE_TRACE"\n'
                'if [ "$FIXTURE_REFUSE" = 1 ]; then\n'
                '  printf "%s\\n" "synthetic permission refusal" >&2; exit 74\n'
                'fi\nexec /usr/bin/chmod "$@"\n',
                encoding="utf-8",
            )
            chmod.chmod(0o700)
            run = subprocess.run(
                ["bash", str(bundle / "install.sh")], cwd=root,
                env={"HOME": str(home), "PATH": f"{tool_dir}:/usr/bin:/bin", "LC_ALL": "C",
                     "FIXTURE_REFUSE": str(int(fail)), "FIXTURE_TRACE": str(marker), "USER": "fixture"},
                capture_output=True, text=True, timeout=10,
            )
            assert (install / "biofeedback").read_bytes() == data
            assert marker.read_text(encoding="utf-8").splitlines() == [
                "+x", "--", str(install / "run.sh"), str(install / "uninstall.sh")]
            if fail:
                assert run.returncode == 74, (run.returncode, run.stdout, run.stderr)
                assert "synthetic permission refusal" in run.stderr
                assert "Zainstalowano Biofeedback" not in run.stdout
                assert shortcut.read_bytes() == previous
            else:
                assert run.returncode == 0, run.stderr
                assert shortcut.read_bytes() != previous
                assert "Zainstalowano Biofeedback" in run.stdout
    print("Permission step failure reports failure and preserves the old shortcut")


if __name__ == "__main__":
    main()
