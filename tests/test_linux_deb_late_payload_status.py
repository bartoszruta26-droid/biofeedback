"""Do not accept a synthetic package if reading its valid payload returns failure."""
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")


@unittest.skipUnless(shutil.which("dpkg-deb"), "requires dpkg-deb")
class LatePayloadStatusTests(unittest.TestCase):
    def test_valid_tar_output_does_not_mask_a_nonzero_extractor_status(self):
        actual = shutil.which("dpkg-deb")
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            stage = root / "stage"
            for name, content in {
                "DEBIAN/control": b"Package: payload-fixture\nVersion: 1\nArchitecture: amd64\n"
                                  b"Maintainer: Fixture <fixture@example.invalid>\nDescription: Synthetic\n",
                BINARY: b"Fictional payload\n",
                DESKTOP: b"[Desktop Entry]\nType=Application\nExec=biofeedback\n"
                         b"Icon=biofeedback\nTerminal=false\n",
                ICON: b"<svg xmlns=\"http://www.w3.org/2000/svg\"/>\n",
            }.items():
                path = stage / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_bytes(content)
            (stage / BINARY).chmod(0o755)
            package = root / "fixture.deb"
            subprocess.run([actual, "--build", "--root-owner-group", stage, package],
                           check=True, capture_output=True, timeout=20)
            wrapper = root / "dpkg-deb"
            wrapper.write_text(
                '#!/bin/sh\nset -eu\n"$FIXTURE_DPKG" "$@"\n'
                'if [ "$1" = --fsys-tarfile ] && [ "$FIXTURE_LATE_FAILURE" = 1 ]; then\n'
                '  printf "%s\\n" "fictional delayed read failure" >&2\n  exit 19\nfi\n',
                encoding="utf-8",
            )
            wrapper.chmod(0o755)

            for fail in (False, True):
                with self.subTest(late_failure=fail):
                    env = {**os.environ, "PATH": str(root) + os.pathsep + os.defpath,
                           "FIXTURE_DPKG": actual, "FIXTURE_LATE_FAILURE": str(int(fail))}
                    result = subprocess.run([sys.executable, CHECKER, package, "--arch", "amd64"],
                                            env=env, capture_output=True, text=True, timeout=20)
                    if fail:
                        self.assertEqual(1, result.returncode)
                        self.assertEqual("", result.stdout)
                        self.assertIn("fictional delayed read failure", result.stderr)
                        self.assertIn("returned non-zero exit status 19", result.stderr)
                    else:
                        self.assertEqual(0, result.returncode, result.stderr)
                        self.assertIn("not installed or run", result.stdout)


if __name__ == "__main__":
    unittest.main()
