"""Check that the Linux bundle copies hidden resources as ordinary files."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

LINUX = Path(__file__).resolve().parents[1] / "packaging/linux"


class HiddenBundleResources(unittest.TestCase):
    def test_root_and_nested_resources_match_the_bundle(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-hidden-bundle-") as directory:
            root = Path(directory)
            bundle = root / "bundle"
            bundle.mkdir()
            for name in ("install.sh", "run.sh", "uninstall.sh", "biofeedback.desktop.in"):
                shutil.copyfile(LINUX / name, bundle / name)
            (bundle / "biofeedback").write_bytes(b"fixture; never executed")
            fixtures = {
                ".bundle-marker": b"fixture root\n",
                "resources/.palette": b"fixture neutral palette\n",
                "resources/ordinary.txt": b"fixture ordinary\n",
            }
            for name, value in fixtures.items():
                path = bundle / name
                path.parent.mkdir(exist_ok=True)
                path.write_bytes(value)
            home = root / "fictional-home"
            home.mkdir()
            tools = root / "tools"
            tools.mkdir()
            ident = tools / "id"
            ident.write_bytes(b"#!/bin/sh\nprintf 'dialout\\n'\n")
            ident.chmod(0o755)
            env = {"HOME": str(home), "PATH": f"{tools}:/usr/bin:/bin",
                   "USER": "fixture", "LC_ALL": "C"}
            result = subprocess.run(
                ["bash", str(bundle / "install.sh")], cwd=root, env=env,
                capture_output=True, timeout=10,
            )
            self.assertEqual(result.returncode, 0, result)
            install = home / ".local/opt/biofeedback"
            for name, value in fixtures.items():
                with self.subTest(resource=name):
                    self.assertTrue((install / name).is_file(), name)
                    self.assertEqual((install / name).read_bytes(), value)


if __name__ == "__main__":
    unittest.main()
