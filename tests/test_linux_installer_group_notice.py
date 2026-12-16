"""Check the installer notice using fictional group output, without changing groups."""
import os
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

LINUX = Path(__file__).resolve().parents[1] / "packaging/linux"


class LinuxInstallerGroupNoticeTest(unittest.TestCase):
    def test_only_exact_group_membership_suppresses_the_advisory_notice(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            tools, bundle = root / "tools", root / "bundle"
            tools.mkdir()
            bundle.mkdir()
            for name in ("install.sh", "biofeedback.desktop.in"):
                shutil.copyfile(LINUX / name, bundle / name)
            for name in ("biofeedback", "run.sh", "uninstall.sh"):
                (bundle / name).write_text("fictional fixture\n", encoding="utf-8")

            identity = tools / "id"
            identity.write_text('#!/bin/sh\nprintf "%s\\n" "$FIXTURE_GROUPS"\n', encoding="utf-8")
            identity.chmod(0o755)

            for index, (groups, warning) in enumerate((
                ("audio dialout video", False),
                ("audio dialout-helper video", True),
                ("audio video", True),
            )):
                with self.subTest(groups=groups):
                    home = root / f"home-{index}"
                    home.mkdir()
                    result = subprocess.run(
                        ["bash", bundle / "install.sh"], cwd=root, text=True, capture_output=True,
                        env={"HOME": str(home), "USER": "fixture-user",
                             "PATH": str(tools) + os.pathsep + os.defpath, "FIXTURE_GROUPS": groups},
                        check=True, timeout=10,
                    )
                    self.assertEqual("nie należy do grupy dialout" in result.stdout, warning)
                    self.assertIn("Zainstalowano Biofeedback w:", result.stdout)
                    self.assertEqual(result.stderr, "")
                    self.assertTrue((home / ".local/share/applications/biofeedback.desktop").is_file())


if __name__ == "__main__":
    unittest.main()
