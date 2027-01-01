"""Check required portable-package metadata names without extracting the archive."""
import io
from pathlib import Path
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, problems
import linux_bundle_acceptance_test as fixture


class BundleMetadataNamesTest(unittest.TestCase):
    def test_similar_metadata_names_do_not_replace_expected_root_entries(self):
        make_archive = fixture.BundleAcceptanceTest().make_archive
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "source.tar.gz"
            candidate = Path(work) / "candidate.tar.gz"
            for required, substitute in (
                ("README.txt", "readme.txt"),
                ("biofeedback.desktop.in", "biofeedback.desktop"),
                ("runtime-dependencies.txt", "docs/runtime-dependencies.txt"),
            ):
                with self.subTest(required=required):
                    for present in (False, True):
                        make_archive(source, missing=None if present else required)
                        with tarfile.open(source, "r:gz") as src, tarfile.open(candidate, "w:gz") as dst:
                            for member in src:
                                if member.isfile():
                                    with src.extractfile(member) as content:
                                        dst.addfile(member, content)
                                else:
                                    dst.addfile(member)
                            payload = b"synthetic alternative"
                            member = tarfile.TarInfo(f"{ROOT}/{substitute}")
                            member.size = len(payload)
                            dst.addfile(member, io.BytesIO(payload))
                        expected = [] if present else [f"{ROOT}/{required}: missing"]
                        self.assertEqual(list(problems(candidate)), expected)


if __name__ == "__main__":
    unittest.main()
