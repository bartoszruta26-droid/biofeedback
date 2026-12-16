"""Check desktop DEB acceptance with real zstd data and mixed control compression."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON, inspect


@unittest.skipUnless(shutil.which("dpkg-deb") and shutil.which("ar"), "dpkg-deb and ar required")
class ZstdDebAcceptanceTest(unittest.TestCase):
    def test_zstd_data_with_uniform_or_mixed_control_compression(self):
        help_text = subprocess.run(["dpkg-deb", "--help"], check=True,
                                   capture_output=True, text=True, timeout=5).stdout
        if "zstd" not in help_text:
            self.skipTest("host dpkg-deb has no zstd encoder")
        with tempfile.TemporaryDirectory() as tmp:
            root = Path(tmp)
            stage = root / "stage"
            for path, text in {
                "DEBIAN/control": "Package: biofeedback-fixture\nVersion: 1\nArchitecture: amd64\n"
                                  "Maintainer: Fixture <fixture@example.test>\nDescription: Local fixture\n",
                BINARY: "synthetic payload, not a program\n",
                DESKTOP: "[Desktop Entry]\nType=Application\nExec=biofeedback\n"
                         "Icon=biofeedback\nTerminal=false\n",
                ICON: '<svg xmlns="http://www.w3.org/2000/svg"/>\n',
            }.items():
                file = stage / path
                file.parent.mkdir(parents=True, exist_ok=True)
                file.write_text(text, encoding="utf-8")
            (stage / BINARY).chmod(0o755)
            for flag, control_member in (("--uniform-compression", "control.tar.zst"),
                                         ("--no-uniform-compression", "control.tar.gz")):
                with self.subTest(flag=flag):
                    package = root / (flag.removeprefix("--") + ".deb")
                    subprocess.run(["dpkg-deb", "-Zzstd", flag, "--build",
                                    "--root-owner-group", stage, package],
                                   check=True, capture_output=True, timeout=20)
                    parts = subprocess.check_output(["ar", "t", package],
                                                    text=True, timeout=5).splitlines()
                    self.assertEqual([p for p in parts if p.startswith("data.tar")],
                                     ["data.tar.zst"])
                    self.assertEqual([p for p in parts if p.startswith("control.tar")],
                                     [control_member])
                    inspect(package, "amd64")


if __name__ == "__main__":
    unittest.main()
