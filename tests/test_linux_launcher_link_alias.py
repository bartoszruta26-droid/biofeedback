"""Exercise launcher aliases with a synthetic portable bundle."""
import json
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

LAUNCHER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class LauncherLinkAliasTest(unittest.TestCase):
    def test_absolute_relative_and_chained_aliases_use_the_bundle(self):
        for folder in ("pakiet próbny", "pakiet próbny\n"):
            with self.subTest(folder=folder), TemporaryDirectory() as work:
                root = Path(work)
                bundle, shortcuts, caller = root / folder, root / "shortcuts", root / "caller"
                for directory in (bundle, shortcuts, caller):
                    directory.mkdir()
                launcher = bundle / "run.sh"
                launcher.write_bytes(LAUNCHER.read_bytes())
                launcher.chmod(0o700)
                app = bundle / "biofeedback"
                app.write_text(
                    "#!/usr/bin/env python3\nimport json, os, sys\n"
                    "print(json.dumps([os.getcwd(), sys.argv[1:]]))\n"
                    "sys.exit(9)\n", encoding="utf-8"
                )
                app.chmod(0o700)
                absolute = shortcuts / "absolute"
                absolute.symlink_to(launcher)
                relative = shortcuts / "relative"
                relative.symlink_to(Path("..") / folder / launcher.name)
                chained = shortcuts / "chained"
                chained.symlink_to(relative.name)
                env = {"HOME": str(root), "PATH": f"{shortcuts}:/usr/bin:/bin", "LC_ALL": "C.UTF-8"}
                args = ["Próba 1", "", "*"]
                for alias in (str(absolute), "../shortcuts/relative", "chained"):
                    with self.subTest(alias=alias):
                        result = subprocess.run(
                            [alias, *args], cwd=caller, env=env, encoding="utf-8",
                            capture_output=True, timeout=5,
                        )
                        self.assertEqual((result.returncode, result.stderr), (9, ""))
                        self.assertEqual(json.loads(result.stdout), [str(bundle), args])


if __name__ == "__main__":
    unittest.main()
