"""Read the same synthetic desktop package across supported data compression types."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(shutil.which("dpkg-deb") and shutil.which("ar"), "dpkg-deb and ar required")
class DesktopPackageCompressionTests(unittest.TestCase):
    def test_checker_reads_identical_layout_with_three_data_encodings(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-deb-compression-") as work:
            root = Path(work)
            stage = root / "stage"
            fields = {
                "DEBIAN/control": (
                    "Package: compression-fixture\nVersion: 1\nArchitecture: amd64\n"
                    "Maintainer: Test <test@example.invalid>\nDescription: Synthetic package\n"
                ),
                BINARY: "not executable code\n",
                DESKTOP: "[Desktop Entry]\nType=Application\nName=Próba\n"
                         "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n",
                ICON: "<svg xmlns='http://www.w3.org/2000/svg'/>\n",
            }
            for name, value in fields.items():
                target = stage / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_text(value, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            for compressor, suffix in (("gzip", ".gz"), ("xz", ".xz"), ("none", "")):
                with self.subTest(compressor=compressor):
                    package = root / f"{compressor}.deb"
                    subprocess.run(["dpkg-deb", "-Z" + compressor, "--build",
                                    "--root-owner-group", stage, package],
                                   check=True, capture_output=True, timeout=30)
                    members = subprocess.check_output(["ar", "t", package], text=True, timeout=15)
                    self.assertEqual([x for x in members.splitlines() if x.startswith("data.tar")],
                                     ["data.tar" + suffix])
                    output = subprocess.run([sys.executable, checker, package, "--arch", "amd64"],
                                            capture_output=True, text=True, timeout=30)
                    self.assertEqual(output.returncode, 0, output.stderr)
                    self.assertIn("not installed or run", output.stdout)
