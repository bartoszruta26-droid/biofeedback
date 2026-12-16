"""Real dpkg-deb fixtures; no install, launch or extraction to the system."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON, inspect

DESKTOP_BYTES = (
    b"[Desktop Entry]\nType=Application\nExec=biofeedback\n"
    b"Icon=biofeedback\nTerminal=false\n"
)


class DesktopMemberTests(unittest.TestCase):
    def test_desktop_must_be_a_nonempty_regular_member(self):
        for kind in ("regular", "empty", "directory", "symlink"):
            with self.subTest(kind=kind), tempfile.TemporaryDirectory() as tmp:
                root = Path(tmp) / "tree"
                (root / "DEBIAN").mkdir(parents=True)
                (root / "DEBIAN/control").write_text(
                    "Package: biofeedback-fixture\nVersion: 1.0\nArchitecture: amd64\n"
                    "Maintainer: Fixture <fixture@example.invalid>\n"
                    "Description: Local acceptance fixture\n",
                    encoding="utf-8",
                )
                binary, desktop, icon = (root / member for member in (BINARY, DESKTOP, ICON))
                for f in (binary, desktop, icon):
                    f.parent.mkdir(parents=True, exist_ok=True)
                binary.write_bytes(b"test bytes, never executed")
                binary.chmod(0o755)
                icon.write_bytes(b"<svg/>")
                if kind == "directory":
                    desktop.mkdir()
                elif kind == "symlink":
                    target = desktop.with_name("fixture-source")
                    target.write_bytes(DESKTOP_BYTES)
                    os.symlink(target.name, desktop)
                else:
                    desktop.write_bytes(DESKTOP_BYTES if kind == "regular" else b"")
                package = Path(tmp) / "fixture.deb"
                subprocess.run(
                    ["dpkg-deb", "--root-owner-group", "--build", str(root), str(package)],
                    check=True, capture_output=True, timeout=10,
                )
                if kind == "regular":
                    self.assertIsNone(inspect(package, "amd64"))
                else:
                    with self.assertRaisesRegex(ValueError, "missing or empty regular file: /" + DESKTOP.replace(".", r"\.")):
                        inspect(package, "amd64")
