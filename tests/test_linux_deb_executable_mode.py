"""Check read-only archive inspection without installing a package."""
import io
from pathlib import Path
import subprocess
import tarfile
import unittest
from unittest.mock import patch

from linux_deb_desktop_acceptance import BINARY, DESKTOP, ICON, inspect


class ExecutableModeTests(unittest.TestCase):
    def test_acceptance_requires_execute_bit_for_ordinary_users(self):
        for mode in (0o755, 0o744):
            with self.subTest(mode=mode):
                stream = io.BytesIO()
                with tarfile.open(fileobj=stream, mode="w") as tar:
                    for path, data, bits in (
                        (BINARY, b"dummy, never executed", mode),
                        (DESKTOP, b"[Desktop Entry]\nType=Application\nExec=biofeedback\nIcon=biofeedback\nTerminal=false\n", 0o644),
                        (ICON, b"<svg/>", 0o644),
                    ):
                        item = tarfile.TarInfo(path)
                        item.mode = bits
                        item.size = len(data)
                        tar.addfile(item, io.BytesIO(data))

                def dpkg(argv, *, stdout=None, **_):
                    if argv[1] == "--field":
                        return subprocess.CompletedProcess(argv, 0, stdout="arm64\n")
                    self.assertEqual(argv[1], "--fsys-tarfile")
                    stdout.write(stream.getvalue())
                    return subprocess.CompletedProcess(argv, 0)

                with patch("linux_deb_desktop_acceptance.subprocess.run", side_effect=dpkg):
                    if mode == 0o755:
                        inspect(Path("fixture.deb"), "arm64")
                    else:
                        with self.assertRaisesRegex(ValueError, "not executable for ordinary users"):
                            inspect(Path("fixture.deb"), "arm64")
