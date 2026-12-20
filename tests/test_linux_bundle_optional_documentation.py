"""Test portable archive layout with ordinary optional bundled documentation."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, DIRECTORIES, REGULAR, EXECUTABLES, problems


def bundle(path, *, omit=None):
    with tarfile.open(path, "w:gz") as archive:
        for directory in [ROOT, *(f"{ROOT}/{name}" for name in sorted(DIRECTORIES))]:
            if directory == omit:
                continue
            entry = tarfile.TarInfo(directory)
            entry.type = tarfile.DIRTYPE
            entry.mode = 0o755
            archive.addfile(entry)
        for name in sorted(REGULAR):
            entry = tarfile.TarInfo(f"{ROOT}/{name}")
            entry.mode = 0o755 if name in EXECUTABLES else 0o644
            entry.size = 7
            archive.addfile(entry, io.BytesIO(b"fixture"))
        for directory in ("examples", "examples/notes"):
            entry = tarfile.TarInfo(f"{ROOT}/{directory}")
            entry.type = tarfile.DIRTYPE
            entry.mode = 0o755
            archive.addfile(entry)
        payload = b"optional documentation fixture"
        note = tarfile.TarInfo(f"{ROOT}/examples/notes/Próba 01.txt")
        note.size = len(payload)
        note.mode = 0o644
        archive.addfile(note, io.BytesIO(payload))


class OptionalBundleContentsTests(unittest.TestCase):
    def test_optional_documentation_is_allowed_with_all_required_entries(self):
        with tempfile.TemporaryDirectory() as work:
            archive = Path(work) / "pakiet próbny.tar.gz"
            bundle(archive)
            self.assertEqual(list(problems(archive)), [])

    def test_optional_documentation_does_not_replace_a_required_directory(self):
        with tempfile.TemporaryDirectory() as work:
            archive = Path(work) / "pakiet próbny.tar.gz"
            bundle(archive, omit=f"{ROOT}/resources")
            self.assertEqual(list(problems(archive)), [f"{ROOT}/resources: missing"])


if __name__ == "__main__":
    unittest.main()
