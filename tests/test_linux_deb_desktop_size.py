"""Exercise the actual desktop-entry byte limit in local synthetic DEBs."""
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).with_name("linux_deb_desktop_acceptance.py")
HEADER = ("[Desktop Entry]\nType=Application\nExec=biofeedback\n"
          "Icon=biofeedback\nTerminal=false\nName=Próba\n").encode("utf-8")


@unittest.skipUnless(shutil.which("dpkg-deb"), "dpkg-deb is required")
class DesktopFileSizeTests(unittest.TestCase):
    def test_size_limit_counts_bytes_and_accepts_exact_limit(self):
        limit = 64 * 1024
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            for size in (limit - 1, limit, limit + 1):
                with self.subTest(size=size):
                    stage = root / str(size)
                    # Use valid UTF-8 whose character count stays below the limit.
                    pairs, tail = divmod(size - len(HEADER) - 2, 2)
                    desktop = HEADER + b"#" + "ż".encode() * pairs + b"x" * tail + b"\n"
                    self.assertEqual(len(desktop), size)
                    self.assertLess(len(desktop.decode("utf-8")), limit)
                    files = {
                        "DEBIAN/control": (
                            b"Package: fixture-desktop-size\nVersion: 1\n"
                            b"Architecture: amd64\nMaintainer: Fixture <f@example.invalid>\n"
                            b"Description: Test fixture\n"
                        ),
                        "usr/bin/biofeedback": b"not a program\n",
                        "usr/share/applications/biofeedback.desktop": desktop,
                        "usr/share/icons/hicolor/scalable/apps/biofeedback.svg": b"fixture\n",
                    }
                    for name, data in files.items():
                        path = stage / name
                        path.parent.mkdir(parents=True, exist_ok=True)
                        path.write_bytes(data)
                    (stage / "usr/bin/biofeedback").chmod(0o755)
                    package = root / f"{size}.deb"
                    subprocess.run(
                        ["dpkg-deb", "--build", "--root-owner-group", str(stage), str(package)],
                        check=True, capture_output=True, timeout=30,
                    )
                    result = subprocess.run(
                        [sys.executable, str(CHECKER), str(package), "--arch", "amd64"],
                        capture_output=True, text=True, timeout=30,
                    )
                    if size <= limit:
                        self.assertEqual(result.returncode, 0, result.stderr)
                        self.assertIn("not installed or run", result.stdout)
                    else:
                        self.assertEqual(result.returncode, 1, result.stderr)
                        self.assertIn("unexpectedly large desktop entry", result.stderr)
                        self.assertFalse(result.stdout)
