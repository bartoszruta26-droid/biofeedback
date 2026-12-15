"""A portable package check reports all independent omissions in one pass."""
from pathlib import Path
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, problems
import linux_bundle_acceptance_test as fixture


class LinuxBundleCombinedFindings(unittest.TestCase):
    def test_multiple_synthetic_defects_are_reported_without_hiding_later_entries(self):
        make_archive = fixture.BundleAcceptanceTest().make_archive
        profiles = [
            (dict(missing="resources", empty="README.txt", nonexec="run.sh",
                  duplicate="install.sh", wrong_type="config"), [
                f"{ROOT}/install.sh: duplicate entry",
                f"{ROOT}/README.txt: not a nonempty regular file",
                f"{ROOT}/config: not a directory",
                f"{ROOT}/resources: missing",
                f"{ROOT}/run.sh: owner execute bit missing",
            ]),
            (dict(missing="runtime-dependencies.txt", empty="biofeedback.desktop.in",
                  nonexec="uninstall.sh"), [
                f"{ROOT}/biofeedback.desktop.in: not a nonempty regular file",
                f"{ROOT}/runtime-dependencies.txt: missing",
                f"{ROOT}/uninstall.sh: owner execute bit missing",
            ]),
            ({}, []),
        ]
        with tempfile.TemporaryDirectory() as work:
            for index, (faults, expected) in enumerate(profiles):
                with self.subTest(profile=index):
                    archive = Path(work) / f"fixture-{index}.tar.gz"
                    make_archive(archive, **faults)
                    self.assertEqual(list(problems(archive)), expected)


if __name__ == "__main__":
    unittest.main()
