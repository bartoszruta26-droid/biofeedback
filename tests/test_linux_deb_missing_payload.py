"""Check ordinary failure reporting for a synthetic DEB with missing data."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(shutil.which("dpkg-deb") and shutil.which("ar"), "requires dpkg-deb and ar")
class MissingPackagePayloadTest(unittest.TestCase):
    def test_readable_metadata_is_not_a_success_when_data_archive_is_missing(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-payload-") as work:
            root = Path(work)
            stage = root / "stage"
            components = {
                "DEBIAN/control": (
                    "Package: payload-fixture\nVersion: 1\nArchitecture: amd64\n"
                    "Maintainer: Test <test@example.invalid>\nDescription: Synthetic fixture\n"
                ),
                BINARY: "not executable code\n",
                DESKTOP: "[Desktop Entry]\nType=Application\nExec=biofeedback\n"
                         "Icon=biofeedback\nTerminal=false\n",
                ICON: "<svg/>\n",
            }
            for name, value in components.items():
                target = stage / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(value, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            good = root / "good.deb"
            broken = root / "missing-data.deb"
            subprocess.run(["dpkg-deb", "-Zgzip", "--build", "--root-owner-group", stage, good],
                           check=True, capture_output=True, timeout=30)
            shutil.copyfile(good, broken)
            subprocess.run(["ar", "d", broken, "data.tar.gz"],
                           check=True, capture_output=True, timeout=15)
            def run(path):
                return subprocess.run([sys.executable, checker, path, "--arch", "amd64"],
                                      capture_output=True, text=True, timeout=30)
            self.assertEqual(run(good).returncode, 0)
            metadata = subprocess.check_output(
                ["dpkg-deb", "--field", broken, "Architecture"], text=True, timeout=15)
            self.assertEqual(metadata.strip(), "amd64")
            result = run(broken)
            self.assertEqual(result.returncode, 1, result.stdout)
            self.assertEqual(result.stdout, "")
            self.assertIn("Desktop package check failed:", result.stderr)
