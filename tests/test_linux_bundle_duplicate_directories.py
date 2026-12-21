"""Repeated directory entries in a synthetic portable archive; no extraction."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import DIRECTORIES, EXECUTABLES, REGULAR, ROOT, problems


def make_archive(path, repeat=None):
    directories = {ROOT} | {f"{ROOT}/{name}" for name in DIRECTORIES}
    with tarfile.open(path, "w:gz") as archive:
        for directory in sorted(directories):
            entry = tarfile.TarInfo(directory)
            entry.type = tarfile.DIRTYPE
            entry.mode = 0o755
            archive.addfile(entry)
        for name in sorted(REGULAR):
            entry = tarfile.TarInfo(f"{ROOT}/{name}")
            entry.mode = 0o755 if name in EXECUTABLES else 0o644
            data = b"synthetic contents"
            entry.size = len(data)
            archive.addfile(entry, io.BytesIO(data))
        if repeat is not None:
            entry = tarfile.TarInfo(repeat)
            entry.type = tarfile.DIRTYPE
            entry.mode = 0o755
            archive.addfile(entry)


class PortableDuplicateDirectoryTests(unittest.TestCase):
    def test_exactly_one_header_per_required_directory(self):
        required = (ROOT, *(f"{ROOT}/{name}" for name in sorted(DIRECTORIES)))
        with tempfile.TemporaryDirectory() as work:
            for repeated_path in (None, *required):
                with self.subTest(path=repeated_path):
                    archive = Path(work) / "fixture.tar.gz"
                    make_archive(archive, repeated_path)
                    expected = [] if repeated_path is None else [
                        f"{repeated_path}: duplicate entry"
                    ]
                    self.assertEqual(list(problems(archive)), expected)


if __name__ == "__main__":
    unittest.main()
