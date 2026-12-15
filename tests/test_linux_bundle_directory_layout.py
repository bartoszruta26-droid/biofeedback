"""Check portable-package directory metadata without extracting any archive."""
from pathlib import Path
import tempfile
import unittest

from linux_bundle_acceptance import DIRECTORIES, ROOT, problems
import linux_bundle_acceptance_test as fixture


class PortableDirectoryLayoutTest(unittest.TestCase):
    def test_root_and_every_required_directory_are_directory_entries(self):
        make_archive = fixture.BundleAcceptanceTest().make_archive
        with tempfile.TemporaryDirectory() as work:
            for leaf in sorted(DIRECTORIES | {ROOT}):
                expected_path = ROOT if leaf == ROOT else f"{ROOT}/{leaf}"
                for kind, options, expected in (
                    ("directory", {}, []),
                    ("regular file", {"wrong_type": leaf},
                     [f"{expected_path}: not a directory"]),
                    ("missing", {"missing": leaf}, [f"{expected_path}: missing"]),
                ):
                    with self.subTest(path=expected_path, kind=kind):
                        archive = Path(work) / "fixture.tar.gz"
                        make_archive(archive, **options)
                        self.assertEqual(list(problems(archive)), expected)


if __name__ == "__main__":
    unittest.main()
