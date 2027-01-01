#!/usr/bin/env python3
"""Exercise the wrapper with option-looking names and trailing newlines."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


def verify_bundle(name):
    with tempfile.TemporaryDirectory(prefix="biofeedback-launch-dash-") as work:
        root = Path(work)
        bundle = root / name
        other = root / "elsewhere"
        bundle.mkdir()
        other.mkdir()
        shutil.copyfile(WRAPPER, bundle / "run.sh")
        stub = bundle / "biofeedback"
        stub.write_text(
            "#!/usr/bin/env python3\n"
            "import json, os, sys\n"
            "print(json.dumps([os.getcwd(), sys.argv[1:]], ensure_ascii=True))\n",
            encoding="utf-8",
        )
        stub.chmod(0o700)
        # Compare the same renamed directory via absolute, child-relative and
        # parent-relative invocation. Bash's own options end before the path.
        for cwd, script in (
            (root, bundle / "run.sh"),
            (root, Path(bundle.name) / "run.sh"),
            (other, Path("..") / bundle.name / "run.sh"),
        ):
            result = subprocess.run(
                ["bash", "--", str(script), "--fixture", ""], cwd=cwd,
                env={"HOME": str(root), "PATH": "/usr/bin:/bin", "LC_ALL": "C.UTF-8"},
                capture_output=True, text=True, timeout=5,
            )
            assert result.returncode == 0, (script, result.returncode, result.stderr)
            assert result.stderr == "", result.stderr
            assert json.loads(result.stdout) == [str(bundle.resolve()), ["--fixture", ""]]


def main():
    for name in ("-pakiet próbny", "pakiet z LF\n"):
        verify_bundle(name)
    print("Three invocation paths per bundle preserve directory bytes and fixture arguments.")


if __name__ == "__main__":
    main()
