"""Synthetic archive fixtures for linux_bundle_acceptance; no extraction."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, DIRECTORIES, REGULAR, EXECUTABLES, problems


class BundleAcceptanceTest(unittest.TestCase):
    def make_archive(self, path, *, missing=None, empty=None, nonexec=None,
                     wrong_type=None, duplicate=None):
        with tarfile.open(path, "w:gz") as archive:
            for name in sorted({ROOT} | {f"{ROOT}/{p}" for p in DIRECTORIES | REGULAR}):
                leaf = name.rsplit("/", 1)[-1]
                if leaf == missing:
                    continue
                member = tarfile.TarInfo(name)
                if (leaf in DIRECTORIES or name == ROOT) and leaf != wrong_type:
                    member.type = tarfile.DIRTYPE
                    member.mode = 0o755
                    archive.addfile(member)
                else:
                    payload = b"" if leaf == empty else b"fixture"
                    member.size = len(payload)
                    member.mode = 0o755 if leaf in EXECUTABLES and leaf != nonexec else 0o644
                    archive.addfile(member, io.BytesIO(payload))
                    if leaf == duplicate:
                        archive.addfile(member, io.BytesIO(payload))

    def test_archive_contract(self):
        cases = [
            ({}, None),
            ({"missing": "resources"}, "resources: missing"),
            ({"missing": "biofeedback"}, "biofeedback: missing"),
            ({"empty": "README.txt"}, "README.txt: not a nonempty regular file"),
            ({"nonexec": "run.sh"}, "run.sh: owner execute bit missing"),
            ({"wrong_type": "config"}, "config: not a directory"),
            ({"duplicate": "install.sh"}, "install.sh: duplicate entry"),
        ]
        with tempfile.TemporaryDirectory() as directory:
            for index, (options, expected) in enumerate(cases):
                with self.subTest(options=options):
                    archive = Path(directory) / f"fixture-{index}.tar.gz"
                    self.make_archive(archive, **options)
                    errors = list(problems(archive))
                    if expected is None:
                        self.assertEqual(errors, [])
                    else:
                        self.assertTrue(any(error.endswith(expected) for error in errors), errors)

    def test_invalid_archive(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "invalid.tar.gz"
            archive.write_bytes(b"not an archive")
            with self.assertRaises((tarfile.TarError, OSError, EOFError)):
                list(problems(archive))


if __name__ == "__main__":
    unittest.main()
