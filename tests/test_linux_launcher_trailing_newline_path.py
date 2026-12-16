"""Synthetic launcher test with a directory name ending in a line break."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class LauncherDirectoryNewlineTest(unittest.TestCase):
    def test_trailing_newline_does_not_select_a_neighbouring_directory(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            real = root / "fikcyjny pakiet\n"
            neighbour = root / "fikcyjny pakiet"
            real.mkdir()
            neighbour.mkdir()
            (real / "run.sh").write_bytes(LAUNCHER.read_bytes())
            for folder, marker in ((real, "real-fixture"), (neighbour, "neighbour-fixture")):
                app = folder / "biofeedback"
                app.write_text(
                    f"#!{sys.executable}\n"
                    "import json, os, sys\n"
                    f"print(json.dumps([{marker!r}, os.getcwd(), sys.argv[1:]]))\n",
                    encoding="utf-8",
                )
                app.chmod(0o700)
            arguments = ["dwie linie\npróby", ""]
            for launcher in (real / "run.sh", Path(real.name) / "run.sh"):
                with self.subTest(path=str(launcher)):
                    result = subprocess.run(
                        ["bash", launcher, *arguments], cwd=root,
                        env={"HOME": str(root), "PATH": os.defpath,
                             "LC_ALL": "C.UTF-8", "CDPATH": ""},
                        capture_output=True, text=True, check=True, timeout=5,
                    )
                    self.assertEqual(result.stderr, "")
                    self.assertEqual(json.loads(result.stdout), ["real-fixture", str(real), arguments])


if __name__ == "__main__":
    unittest.main()
