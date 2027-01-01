"""Synthetic portable archive checks; never extract or run a member."""
from pathlib import Path
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, problems
import linux_bundle_acceptance_test as fixture


class BundleExecutableContentTest(unittest.TestCase):
    def test_empty_executable_is_rejected_even_with_owner_execute(self):
        make_archive = fixture.BundleAcceptanceTest().make_archive
        with tempfile.TemporaryDirectory() as directory:
            archive = Path(directory) / "portable.tar.gz"
            make_archive(archive)
            self.assertEqual(list(problems(archive)), [])
            for member in ("biofeedback", "run.sh", "install.sh", "uninstall.sh"):
                with self.subTest(member=member):
                    make_archive(archive, empty=member)
                    self.assertEqual(
                        list(problems(archive)),
                        [f"{ROOT}/{member}: not a nonempty regular file"],
                    )


if __name__ == "__main__":
    unittest.main()
