"""Check that portable-bundle diagnostics report all independent findings."""
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

from linux_bundle_acceptance import ROOT
import linux_bundle_acceptance_test as fixture_support

CHECKER = Path(__file__).with_name("linux_bundle_acceptance.py")


class BundleDiagnosticBatchTests(unittest.TestCase):
    def test_multiple_independent_findings_do_not_hide_each_other(self):
        with tempfile.TemporaryDirectory() as working:
            root = Path(working)
            archive = root / "synthetic-bundle.tar.gz"
            fixture = fixture_support.BundleAcceptanceTest()
            fixture.make_archive(archive, missing="resources", empty="README.txt",
                                 nonexec="uninstall.sh", wrong_type="config")
            # This is the command users run before unpacking a bundle.
            result = subprocess.run(
                [sys.executable, CHECKER, archive], cwd=root,
                env={**os.environ, "LC_ALL": "C", "HOME": working},
                text=True, capture_output=True, timeout=10,
            )
            self.assertEqual(result.returncode, 1)
            self.assertEqual(result.stdout, "")
            self.assertEqual(result.stderr.splitlines(), [
                f"{ROOT}/README.txt: not a nonempty regular file",
                f"{ROOT}/config: not a directory",
                f"{ROOT}/resources: missing",
                f"{ROOT}/uninstall.sh: owner execute bit missing",
            ])
            self.assertEqual(sorted(path.name for path in root.iterdir()), [archive.name])
