#!/usr/bin/env python3
"""Locate the executable beside a launcher found on PATH, not in cwd."""
import json
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class PathLauncherTest(unittest.TestCase):
    def test_path_invocation_keeps_bundle_identity_and_arguments(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-path-") as work:
            root = Path(work)
            outside = root / "start"
            outside.mkdir()
            for name in ("pakiet próbny", "drugi pakiet"):
                (root / name).mkdir()
                shutil.copyfile(WRAPPER, root / name / "run.sh")
                (root / name / "run.sh").chmod(0o700)
            for bundle in (outside, root / "pakiet próbny", root / "drugi pakiet"):
                stub = bundle / "biofeedback"
                stub.write_text(
                    "#!/usr/bin/env python3\n"
                    "import json, os, sys\n"
                    "print(json.dumps([os.getcwd(), sys.argv[1:]], ensure_ascii=True))\n",
                    encoding="utf-8",
                )
                stub.chmod(0o700)
            first, second = root / "pakiet próbny", root / "drugi pakiet"
            for preferred, alternate in ((first, second), (second, first)):
                with self.subTest(bundle=preferred.name):
                    run = subprocess.run(
                        ["run.sh", "--fixture", "dwa słowa", "", "*"], cwd=outside,
                        env={"HOME": str(root), "LC_ALL": "C.UTF-8",
                             "PATH": f"{preferred}:{alternate}:/usr/bin:/bin"},
                        text=True, capture_output=True, timeout=5,
                    )
                    self.assertEqual(run.returncode, 0, run.stderr)
                    self.assertFalse(run.stderr)
                    self.assertEqual(json.loads(run.stdout),
                                     [str(preferred), ["--fixture", "dwa słowa", "", "*"]])


if __name__ == "__main__":
    unittest.main()
