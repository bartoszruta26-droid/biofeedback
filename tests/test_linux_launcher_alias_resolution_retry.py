"""A transient launcher alias resolution failure does not start the program."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest


LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class LauncherAliasResolutionTests(unittest.TestCase):
    def test_explicit_retry_after_resolution_error_uses_the_bundle(self):
        with TemporaryDirectory() as temporary:
            work = Path(temporary).resolve()
            bundle, links, tools = (work / name for name in ("bundle", "links", "bin"))
            for folder in (bundle, links, tools):
                folder.mkdir()
            shutil.copyfile(LAUNCHER, bundle / "run.sh")
            alias = links / "start"
            alias.symlink_to("../bundle/run.sh")
            for folder, label in ((bundle, "bundle"), (links, "unrelated")):
                app = folder / "biofeedback"
                app.write_text(f"#!/bin/bash\nprintf '%s\\n' {label}\n", encoding="utf-8")
                app.chmod(0o755)
            readlink = tools / "readlink"
            readlink.write_text("#!/bin/bash\nexit 1\n", encoding="utf-8")
            readlink.chmod(0o755)

            def run():
                return subprocess.run(
                    ["bash", str(alias)], cwd=work, capture_output=True, text=True,
                    encoding="utf-8", timeout=5,
                    env={"PATH": str(tools) + os.pathsep + os.defpath, "LC_ALL": "C"},
                )

            failed = run()
            self.assertEqual(failed.returncode, 127, failed)
            self.assertEqual(failed.stdout, "")
            self.assertIn("nie można odnaleźć pliku launchera wskazanego przez dowiązanie", failed.stderr)
            readlink.unlink()
            retried = run()
            self.assertEqual(retried.returncode, 0, retried.stderr)
            self.assertEqual(retried.stdout, "bundle\n")
            self.assertEqual(retried.stderr, "")


if __name__ == "__main__":
    unittest.main()
