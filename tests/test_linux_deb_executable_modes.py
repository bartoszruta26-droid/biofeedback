"""Check DEB executable mode for ordinary users without installing or running it."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


class PackageModeAcceptance(unittest.TestCase):
    def test_owner_or_group_execute_is_not_a_substitute_for_other_execute(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-mode-") as tmp:
            root = Path(tmp)
            stage = root / "stage"
            files = {
                "DEBIAN/control": "Package: biofeedback-fixture\nVersion: 1\n"
                    "Architecture: amd64\nMaintainer: Fixture <test@example.invalid>\n"
                    "Description: Synthetic mode check\n",
                BINARY: "Fictional bytes, never executed.\n",
                DESKTOP: "[Desktop Entry]\nType=Application\nName=Fixture\n"
                    "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n",
                ICON: '<svg xmlns="http://www.w3.org/2000/svg"/>',
            }
            for name, value in files.items():
                path = stage / name
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text(value, encoding="utf-8")
            for mode, accepted in ((0o755, True), (0o744, False), (0o754, False)):
                with self.subTest(mode=oct(mode)):
                    (stage / BINARY).chmod(mode)
                    archive = root / f"fixture-{mode:o}.deb"
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                                   check=True, capture_output=True, timeout=15)
                    result = subprocess.run([sys.executable, checker, archive, "--arch", "amd64"],
                                            capture_output=True, text=True, timeout=15)
                    if accepted:
                        self.assertEqual(0, result.returncode, result.stderr)
                        self.assertIn("not installed or run", result.stdout)
                    else:
                        self.assertEqual(1, result.returncode, result.stderr)
                        self.assertIn("is not executable for ordinary users", result.stderr)
                        self.assertEqual("", result.stdout)


if __name__ == "__main__":
    unittest.main()
