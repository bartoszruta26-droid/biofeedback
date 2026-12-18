#!/usr/bin/env python3
"""Exercise the actual Linux launch wrapper with an isolated fake executable."""
import json
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

wrapper = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"
with tempfile.TemporaryDirectory(prefix="biofeedback-launch-") as work:
    root = Path(work)
    bundle = root / "synthetic bundle"
    outside = root / "elsewhere"
    home = root / "synthetic home"
    for folder in (bundle, outside, home):
        folder.mkdir()
    launch = bundle / "run.sh"
    shutil.copyfile(wrapper, launch)
    stub = bundle / "biofeedback"
    stub.write_text(
        '#!/usr/bin/env python3\n'
        'import json, os, sys\n'
        'print(json.dumps({"cwd": os.getcwd(), "argv": sys.argv[1:]}))\n'
        'raise SystemExit(7)\n',
        encoding="utf-8",
    )
    stub.chmod(stub.stat().st_mode | stat.S_IXUSR)

    arguments = ["--fixture", "two words", "", "*"]
    def run(*values):
        return subprocess.run(
            ["bash", str(launch), *values],
            cwd=outside,
            env={"HOME": str(home), "PATH": "/usr/local/bin:/usr/bin:/bin", "LC_ALL": "C"},
            capture_output=True,
            encoding="utf-8",
            timeout=10,
        )

    completed = run(*arguments)
    assert completed.returncode == 7, (completed.returncode, completed.stderr)
    assert not completed.stderr, completed.stderr
    assert json.loads(completed.stdout) == {"cwd": str(bundle.resolve()), "argv": arguments}


    # A relative launcher can be reached from cwd even when CDPATH also
    # contains a directory with the same name. The actual bundle must win.
    decoy = outside / "decoy"
    (decoy / bundle.name).mkdir(parents=True)
    env = {"HOME": str(home), "PATH": "/usr/local/bin:/usr/bin:/bin",
           "LC_ALL": "C", "CDPATH": str(decoy)}
    relative = Path("..") / bundle.name / "run.sh"
    # Test the relative path that starts with a normal path component too:
    # Bash consults CDPATH for that form, unlike an initial ../ component.
    for cwd, relative in ((outside, relative), (root, Path(bundle.name) / "run.sh")):
        result = subprocess.run(
            ["bash", str(relative), *arguments], cwd=cwd, env=env,
            capture_output=True, text=True, timeout=10,
        )
        assert result.returncode == 7, (result.returncode, result.stderr)
        assert not result.stderr, result.stderr
        assert json.loads(result.stdout) == {"cwd": str(bundle.resolve()), "argv": arguments}

    stub.unlink()
    missing = run()
    assert missing.returncode == 127, (missing.returncode, missing.stderr)
    assert not missing.stdout, missing.stdout
    assert missing.stderr == (
        "Biofeedback: nie znaleziono programu w katalogu pakietu.\n"
    ), missing.stderr

print("Linux launch wrapper: arguments, working directory, exit status, missing executable passed")
