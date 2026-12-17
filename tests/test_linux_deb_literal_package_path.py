#!/usr/bin/env python3
"""Run the existing desktop receipt check on inert packages at literal paths."""
from pathlib import Path
from shutil import copyfile, which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb is required")
class LiteralPackagePathTests(unittest.TestCase):
    def test_relative_path_with_spaces_and_polish_letters(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py").resolve()
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            stage = root / "stage"
            for name, content in {
                "DEBIAN/control": (
                    "Package: fixture-path\nVersion: 1\nArchitecture: amd64\n"
                    "Maintainer: Fixture <fixture@example.invalid>\nDescription: Inert archive\n"
                ),
                BINARY: "Inert fixture, no program code.\n",
                DESKTOP: (
                    "[Desktop Entry]\nType=Application\nName=Fixture\n"
                    "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n"
                ),
                ICON: '<svg xmlns="http://www.w3.org/2000/svg"/>\n',
            }.items():
                item = stage / name
                item.parent.mkdir(parents=True, exist_ok=True)
                item.write_text(content, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            plain = root / "reference.deb"
            subprocess.run(
                ["dpkg-deb", "--build", "--root-owner-group", stage, plain],
                capture_output=True, check=True, timeout=15,
            )
            translated = root / "Katalog prób" / "Paczka ćwiczeń.deb"
            translated.parent.mkdir()
            copyfile(plain, translated)
            before = plain.read_bytes()

            def check(target):
                return subprocess.run(
                    [sys.executable, checker, target, "--arch", "amd64"],
                    cwd=root, capture_output=True, text=True, timeout=15,
                )

            baseline = check(plain.name)
            actual = check(translated.relative_to(root))
            self.assertEqual(0, baseline.returncode, baseline.stderr)
            self.assertEqual(0, actual.returncode, actual.stderr)
            self.assertEqual(baseline.stdout, actual.stdout)
            self.assertIn("not installed or run", actual.stdout)
            self.assertEqual("", actual.stderr)
            self.assertEqual(before, translated.read_bytes())

            missing = check(Path("Katalog prób") / "Paczka cwiczen.deb")
            self.assertEqual(1, missing.returncode)
            self.assertEqual("", missing.stdout)
            self.assertIn("Desktop package check failed:", missing.stderr)


if __name__ == "__main__":
    unittest.main()
