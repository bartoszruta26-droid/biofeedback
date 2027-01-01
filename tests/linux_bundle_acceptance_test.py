"""Synthetic archive fixtures for linux_bundle_acceptance; no extraction."""
import io
import subprocess
import sys
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, DIRECTORIES, REGULAR, EXECUTABLES, problems


class BundleAcceptanceTest(unittest.TestCase):
    def make_archive(self, path, *, missing=None, empty=None, nonexec=None,
                     wrong_type=None, duplicate=None, launcher_mode=None):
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
                    if leaf == "run.sh" and launcher_mode is not None:
                        member.mode = launcher_mode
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

    def test_local_launcher_needs_owner_execute_not_group_or_other_execute(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "launcher.tar.gz"
            for mode, accepted in ((0o700, True), (0o650, False), (0o641, False)):
                with self.subTest(mode=oct(mode)):
                    self.make_archive(archive, launcher_mode=mode)
                    expected = [] if accepted else [f"{ROOT}/run.sh: owner execute bit missing"]
                    self.assertEqual(list(problems(archive)), expected)

    def test_cli_separates_success_and_missing_entry(self):
        checker = Path(__file__).with_name("linux_bundle_acceptance.py").resolve()
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "fixture.tar.gz"
            for missing, status in ((None, 0), ("runtime-dependencies.txt", 1)):
                with self.subTest(missing=missing):
                    self.make_archive(archive, missing=missing)
                    result = subprocess.run(
                        [sys.executable, str(checker), str(archive)],
                        cwd=directory, capture_output=True, text=True, timeout=10,
                    )
                    self.assertEqual(result.returncode, status, result.stderr)
                    if status:
                        self.assertEqual(result.stdout, "")
                        self.assertIn(f"{ROOT}/{missing}: missing", result.stderr)
                    else:
                        self.assertIn("expected paths and file modes verified", result.stdout)
                        self.assertEqual(result.stderr, "")

    def test_invalid_archive(self):
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "invalid.tar.gz"
            archive.write_bytes(b"not an archive")
            with self.assertRaises((tarfile.TarError, OSError, EOFError)):
                list(problems(archive))


if __name__ == "__main__":
    unittest.main()
