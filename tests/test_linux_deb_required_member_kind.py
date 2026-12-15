"""Required desktop-package entries are regular files in the archive."""
from pathlib import Path
from shutil import which
import subprocess
import sys
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON


@unittest.skipUnless(which("dpkg-deb"), "dpkg-deb required")
class DesktopPackageMemberKindTests(unittest.TestCase):
    def test_regular_entries_do_not_include_links_to_fixture_files(self):
        checker = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
        desktop = ("[Desktop Entry]\nType=Application\nName=Próba\n"
                   "Exec=biofeedback\nIcon=biofeedback\nTerminal=false\n")
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for index, member in enumerate((None, BINARY, DESKTOP, ICON)):
                with self.subTest(member=member):
                    stage = root / str(index)
                    for name, contents in {
                        "DEBIAN/control": (
                            "Package: fixture-kind\nVersion: 1\nArchitecture: amd64\n"
                            "Maintainer: Fixture <fixture@example.test>\nDescription: Fixture\n"
                        ),
                        BINARY: "not an executable program\n",
                        DESKTOP: desktop,
                        ICON: "<svg xmlns='http://www.w3.org/2000/svg'/>\n",
                    }.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        if name == member:
                            target = path.with_name("fixture-target")
                            target.write_text(contents, encoding="utf-8")
                            target.chmod(0o755)
                            path.symlink_to(target.name)
                        else:
                            path.write_text(contents, encoding="utf-8")
                            if name == BINARY:
                                path.chmod(0o755)
                    archive = root / f"{index}.deb"
                    subprocess.run(["dpkg-deb", "--build", "--root-owner-group", stage, archive],
                                   check=True, capture_output=True, timeout=30)
                    outcome = subprocess.run(
                        [sys.executable, checker, archive, "--arch", "amd64"],
                        capture_output=True, text=True, timeout=30,
                    )
                    if member is None:
                        self.assertEqual(outcome.returncode, 0, outcome.stderr)
                        self.assertIn("not installed or run", outcome.stdout)
                    else:
                        self.assertEqual(outcome.returncode, 1)
                        self.assertFalse(outcome.stdout)
                        self.assertIn("missing or empty regular file: /" + member, outcome.stderr)
