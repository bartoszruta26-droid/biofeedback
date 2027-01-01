#!/usr/bin/env python3
"""The launcher's working directory follows the file reached by the OS."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


WRAPPER = Path(__file__).resolve().parents[1] / "packaging/linux/run.sh"


class PhysicalParentTest(unittest.TestCase):
    def test_dotdot_after_directory_symlink_uses_actual_bundle(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-physical-") as work:
            root = Path(work)
            expected = root / "storage" / "portable"
            other = root / "portable"
            (root / "storage" / "nested").mkdir(parents=True)
            (root / "jump").symlink_to("storage/nested", target_is_directory=True)
            for bundle, label in ((expected, "actual"), (other, "sibling")):
                bundle.mkdir()
                shutil.copyfile(WRAPPER, bundle / "run.sh")
                program = bundle / "biofeedback"
                program.write_text(
                    "#!/bin/bash\n"
                    f"printf '%s\\n' {label}\n"
                    "printf '%s\\n' \"$PWD\"\n",
                    encoding="utf-8",
                )
                program.chmod(0o700)
            for invocation in ("jump/../portable/run.sh", str(root / "jump/../portable/run.sh")):
                with self.subTest(invocation=invocation):
                    result = subprocess.run(
                        ["bash", "--", invocation], cwd=root,
                        env={"PATH": os.defpath, "HOME": work},
                        capture_output=True, text=True, timeout=10,
                    )
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(result.stderr, "")
                    self.assertEqual(result.stdout.splitlines(), ["actual", str(expected)])


if __name__ == "__main__":
    unittest.main()
