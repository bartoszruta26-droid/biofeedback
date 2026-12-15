"""The portable-bundle checker treats a selected filename as one literal path."""
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import DIRECTORIES, EXECUTABLES, REGULAR, ROOT

CHECKER = Path(__file__).resolve().with_name("linux_bundle_acceptance.py")


class BundleCliFilenames(unittest.TestCase):
    def test_generated_archives_with_spaces_and_polish_text(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for name in ("paczka próbna.tar.gz", "-druga próba.tar.gz"):
                with self.subTest(name=name):
                    path = root / name
                    with tarfile.open(path, "w:gz") as archive:
                        for entry in sorted({ROOT} | {f"{ROOT}/{p}" for p in DIRECTORIES | REGULAR}):
                            member = tarfile.TarInfo(entry)
                            leaf = entry.rsplit("/", 1)[-1]
                            if entry == ROOT or leaf in DIRECTORIES:
                                member.type = tarfile.DIRTYPE
                                archive.addfile(member)
                            else:
                                member.mode = 0o700 if leaf in EXECUTABLES else 0o644
                                data = b"synthetic"
                                member.size = len(data)
                                archive.addfile(member, io.BytesIO(data))
                    before = path.read_bytes()
                    result = subprocess.run([sys.executable, str(CHECKER), "--", name],
                                            cwd=root, capture_output=True, timeout=5)
                    self.assertEqual(result.returncode, 0, result.stderr)
                    self.assertEqual(result.stderr, b"")
                    self.assertIn(b"expected paths and file modes verified", result.stdout)
                    self.assertEqual(path.read_bytes(), before)
                    self.assertFalse((root / ROOT).exists())
