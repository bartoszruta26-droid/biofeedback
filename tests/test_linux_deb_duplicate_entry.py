"""No duplicate desktop entry can receive a successful DEB check."""
import io
from pathlib import Path
import shutil
import subprocess
import sys
import tarfile
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
DESKTOP = "usr/share/applications/biofeedback.desktop"
ENTRY = b"[Desktop Entry]\nType=Application\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n"


def add(tar, name, data, mode=0o644):
    header = tarfile.TarInfo(name)
    header.size = len(data)
    header.mode = mode
    tar.addfile(header, io.BytesIO(data))


@unittest.skipUnless(shutil.which("dpkg-deb") and shutil.which("ar"), "dpkg-deb and ar are required")
class DesktopPackageDuplicates(unittest.TestCase):
    def test_repeated_desktop_entry_is_rejected_even_when_both_members_are_valid(self):
        for suffix in ("none", "same", "dot-prefix"):
            with self.subTest(suffix=suffix), tempfile.TemporaryDirectory() as work:
                root = Path(work)
                (root / "debian-binary").write_bytes(b"2.0\n")
                with tarfile.open(root / "control.tar.gz", "w:gz") as ctrl:
                    add(ctrl, "./control", b"Package: fixture-duplicate\nVersion: 1\n"
                        b"Architecture: amd64\nMaintainer: Fixture <f@example.invalid>\n"
                        b"Description: Synthetic desktop check\n")
                with tarfile.open(root / "data.tar.gz", "w:gz") as data:
                    add(data, "usr/bin/biofeedback", b"synthetic fixture\n", 0o755)
                    add(data, DESKTOP, ENTRY)
                    add(data, "usr/share/icons/hicolor/scalable/apps/biofeedback.svg", b"fixture")
                    if suffix != "none":
                        add(data, ("./" if suffix == "dot-prefix" else "") + DESKTOP, ENTRY)
                subprocess.run(["ar", "rc", "fixture.deb", "debian-binary", "control.tar.gz", "data.tar.gz"],
                               cwd=root, check=True, capture_output=True, timeout=10)
                result = subprocess.run(
                    [sys.executable, str(CHECKER), str(root / "fixture.deb"), "--arch", "amd64"],
                    capture_output=True, text=True, timeout=15,
                )
                if suffix == "none":
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertIn("not installed or run", result.stdout)
                else:
                    self.assertEqual(result.returncode, 1, result.stderr)
                    self.assertIn("duplicate package entry: /" + DESKTOP, result.stderr)
                    self.assertFalse(result.stdout)
