"""Exercise portable bundle inspector CLI on unreadable local fixtures."""
import io
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
import unittest

from linux_bundle_acceptance import ROOT, REGULAR, DIRECTORIES, EXECUTABLES


class PortableReadErrorTests(unittest.TestCase):
    def test_unreadable_archive_is_distinct_from_success_and_incomplete_layout(self):
        checker = Path(__file__).with_name("linux_bundle_acceptance.py")
        with tempfile.TemporaryDirectory(prefix="biofeedback-portable-read-") as folder:
            root = Path(folder)
            good = root / "good.tar.gz"
            with tarfile.open(good, "w:gz") as archive:
                for name in ("", *sorted(DIRECTORIES)):
                    member = tarfile.TarInfo(ROOT + ("/" + name if name else ""))
                    member.type = tarfile.DIRTYPE
                    archive.addfile(member)
                for name in sorted(REGULAR):
                    payload = b"fixture bytes, not an executable"
                    member = tarfile.TarInfo(f"{ROOT}/{name}")
                    member.mode = 0o755 if name in EXECUTABLES else 0o644
                    member.size = len(payload)
                    archive.addfile(member, io.BytesIO(payload))

            truncated = root / "truncated.tar.gz"
            truncated.write_bytes(good.read_bytes()[:16])
            wrong_type = root / "plain.tar.gz"
            wrong_type.write_text("fixture is not a gzip archive\n", encoding="utf-8")

            def run(path):
                return subprocess.run([sys.executable, checker, path],
                                      capture_output=True, text=True, timeout=10)

            clean = run(good)
            self.assertEqual(clean.returncode, 0, clean.stderr)
            self.assertIn("expected paths and file modes verified", clean.stdout)
            self.assertEqual(clean.stderr, "")
            for name in (truncated, wrong_type, root / "missing.tar.gz"):
                with self.subTest(case=name.name):
                    failed = run(name)
                    self.assertEqual(failed.returncode, 1)
                    self.assertEqual(failed.stdout, "")
                    self.assertTrue(failed.stderr.startswith("Unable to inspect archive:"))
                    self.assertNotIn("Traceback", failed.stderr)


if __name__ == "__main__":
    unittest.main()
