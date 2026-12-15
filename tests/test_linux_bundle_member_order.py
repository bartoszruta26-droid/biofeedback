"""Synthetic portable bundles: physical member order does not affect acceptance."""
import io
import tarfile
import tempfile
import unittest
from pathlib import Path

from linux_bundle_acceptance import DIRECTORIES, EXECUTABLES, REGULAR, ROOT, problems


class TarMemberOrderTests(unittest.TestCase):
    def test_members_may_precede_directories_and_findings_stay_sorted(self):
        names = sorted({ROOT} | {f"{ROOT}/{leaf}" for leaf in DIRECTORIES | REGULAR})
        both_orders = (names, list(reversed(names)))

        with tempfile.TemporaryDirectory() as directory:
            path = Path(directory) / "synthetic.tar.gz"
            for broken in (False, True):
                for ordering in both_orders:
                    with self.subTest(broken=broken, root_first=ordering[0] == ROOT):
                        with tarfile.open(path, "w:gz") as bundle:
                            for name in ordering:
                                leaf = name.rsplit("/", 1)[-1]
                                member = tarfile.TarInfo(name)
                                if leaf in DIRECTORIES or name == ROOT:
                                    member.type = tarfile.DIRTYPE
                                    member.mode = 0o755
                                    bundle.addfile(member)
                                else:
                                    payload = b"" if broken and leaf == "README.txt" else b"fixture"
                                    member.size = len(payload)
                                    member.mode = 0o755 if leaf in EXECUTABLES else 0o644
                                    if broken and leaf == "run.sh":
                                        member.mode = 0o644
                                    bundle.addfile(member, io.BytesIO(payload))
                        expected = [f"{ROOT}/README.txt: not a nonempty regular file",
                                    f"{ROOT}/run.sh: owner execute bit missing"] if broken else []
                        self.assertEqual(list(problems(path)), expected)
