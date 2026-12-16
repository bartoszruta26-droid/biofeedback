"""Isolated acceptance for timeouts in the DEB verifier; no package install."""
from contextlib import redirect_stderr, redirect_stdout
from io import StringIO
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import linux_deb_desktop_acceptance as verifier


class DebReadDeadlineTests(unittest.TestCase):
    def test_timeout_at_each_read_stage_is_reported_without_success(self):
        for stage in ("--field", "--fsys-tarfile"):
            with self.subTest(stage=stage), tempfile.TemporaryDirectory() as tmp:
                fixture = Path(tmp) / "fictional.deb"
                fixture.write_bytes(b"fixture, subprocess mocked")
                calls = []
                out, err = StringIO(), StringIO()

                def run(args, **options):
                    call = args[1]
                    calls.append(call)
                    self.assertTrue(options["check"])
                    self.assertEqual(options["timeout"], {"--field": 30, "--fsys-tarfile": 60}[call])
                    if call == stage:
                        raise subprocess.TimeoutExpired(args, options["timeout"])
                    self.assertEqual(call, "--field")
                    return subprocess.CompletedProcess(args, 0, stdout="amd64\n")

                with patch.object(verifier.subprocess, "run", side_effect=run), \
                     patch("sys.argv", [str(fixture), str(fixture), "--arch", "amd64"]), \
                     redirect_stdout(out), redirect_stderr(err):
                    with self.assertRaises(SystemExit) as raised:
                        verifier.main()
                self.assertEqual(raised.exception.code, 1)
                self.assertEqual(calls, ["--field"] if stage == "--field" else ["--field", "--fsys-tarfile"])
                self.assertEqual(out.getvalue(), "")
                self.assertIn("Desktop package check failed:", err.getvalue())
                self.assertIn("timed out", err.getvalue())
                self.assertIn(stage, err.getvalue())
                self.assertEqual(fixture.read_bytes(), b"fixture, subprocess mocked")
