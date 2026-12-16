"""Portable bundles are inspected without relying on builder identity or time."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, DIRECTORIES, REGULAR, EXECUTABLES, problems


class BundleBuildMetadata(unittest.TestCase):
    def test_owner_and_build_time_do_not_change_the_package_verdict(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            for uid, stamp in ((0, 0), (1000, 1700000000)):
                for executable in (True, False):
                    with self.subTest(uid=uid, stamp=stamp, executable=executable):
                        path = root / f"{uid}-{executable}.tar.gz"
                        with tarfile.open(path, "w:gz") as archive:
                            for name in sorted({ROOT} | {f"{ROOT}/{p}" for p in DIRECTORIES | REGULAR}):
                                member = tarfile.TarInfo(name)
                                member.uid = member.gid = uid
                                member.mtime = stamp
                                leaf = name.rsplit("/", 1)[-1]
                                if name == ROOT or leaf in DIRECTORIES:
                                    member.type = tarfile.DIRTYPE
                                    archive.addfile(member)
                                else:
                                    payload = b"fixture"
                                    member.size = len(payload)
                                    allowed = leaf in EXECUTABLES and (leaf != "run.sh" or executable)
                                    member.mode = 0o700 if allowed else 0o600
                                    archive.addfile(member, io.BytesIO(payload))
                        expected = [] if executable else [f"{ROOT}/run.sh: owner execute bit missing"]
                        self.assertEqual(list(problems(path)), expected)
            self.assertFalse((root / ROOT).exists())
