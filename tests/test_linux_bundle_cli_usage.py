"""Verify usage diagnostics without opening a portable bundle."""
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest

CHECKER = Path(__file__).resolve().with_name("linux_bundle_acceptance.py")


class BundleCliUsage(unittest.TestCase):
    def test_usage_is_distinct_from_archive_inspection(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            fixture = root / "not-a-bundle.tar.gz"
            fixture.write_bytes(b"deliberately plain fixture")
            cases = (("--help",), (), (fixture.name, "second.tar.gz"))
            for args in cases:
                with self.subTest(args=args):
                    result = subprocess.run(
                        [sys.executable, str(CHECKER), *args], cwd=root,
                        capture_output=True, timeout=5, check=False,
                    )
                    self.assertNotIn(b"Unable to inspect archive", result.stderr)
                    if args == ("--help",):
                        self.assertEqual(result.returncode, 0)
                        self.assertIn(b"usage:", result.stdout)
                        self.assertEqual(result.stderr, b"")
                    else:
                        self.assertEqual(result.returncode, 2)
                        self.assertEqual(result.stdout, b"")
                        self.assertIn(b"usage:", result.stderr)
            self.assertEqual(fixture.read_bytes(), b"deliberately plain fixture")
            self.assertEqual(list(root.iterdir()), [fixture])
