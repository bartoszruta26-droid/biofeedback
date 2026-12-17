"""Check localized launcher labels and CRLF in disposable Debian archives."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
LAUNCHER = (
    "[Desktop Entry]", "Type=Application", "Name=Fixture",
    "Name[pl]=Zażółć próbę", "Comment[pl]=Fikcyjny skrót",
    "Exec=biofeedback", "Icon=biofeedback", "Terminal=false", "",
)


@unittest.skipUnless(which("dpkg-deb"), "requires dpkg-deb")
class LocalizedLauncherTest(unittest.TestCase):
    def test_translated_labels_neither_break_nor_replace_the_launcher(self):
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-locale-") as directory:
            root = Path(directory)
            for case, separator, has_exec in (
                ("lf", "\n", True), ("crlf", "\r\n", True),
                ("no-base-exec", "\r\n", False),
            ):
                with self.subTest(case=case):
                    stage = root / case
                    launcher = separator.join(LAUNCHER)
                    if not has_exec:
                        launcher = launcher.replace("Exec=biofeedback", "Exec[pl]=biofeedback")
                    for name, text in {
                        "DEBIAN/control": (
                            "Package: biofeedback-fixture\nVersion: 1\nArchitecture: amd64\n"
                            "Maintainer: Fixture <fixture@example.test>\nDescription: Fixture only\n"
                        ),
                        BINARY: "Fictional data; never executed.\n",
                        DESKTOP: launcher,
                        ICON: "<svg/>\n",
                    }.items():
                        file = stage / name
                        file.parent.mkdir(parents=True, exist_ok=True)
                        file.write_bytes(text.encode("utf-8"))
                    (stage / BINARY).chmod(0o755)
                    archive = stage.with_suffix(".deb")
                    subprocess.run(
                        ["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                        check=True, capture_output=True, timeout=30,
                    )
                    result = subprocess.run(
                        [sys.executable, CHECKER, archive, "--arch", "amd64"],
                        capture_output=True, text=True, timeout=30,
                    )
                    if has_exec:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)
                    else:
                        self.assertEqual(result.returncode, 1, result)
                        self.assertIn("desktop entry Exec must be", result.stderr)
                        self.assertEqual(result.stdout, "")


if __name__ == "__main__":
    unittest.main()
