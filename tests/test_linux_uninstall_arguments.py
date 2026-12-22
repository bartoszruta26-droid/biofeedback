#!/usr/bin/env python3
"""Check that help and bad arguments do not begin local uninstallation."""
import os
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "packaging/linux/uninstall.sh"


@unittest.skipUnless(shutil.which("bash"), "Requires Bash")
class UninstallArgumentTests(unittest.TestCase):
    def setUp(self):
        work = TemporaryDirectory()
        self.addCleanup(work.cleanup)
        base = Path(work.name)
        self.home = base / "fake-home"
        self.home.mkdir()
        self.bin = base / "bin"
        self.bin.mkdir()
        self.trace = base / "rm-called"
        recorder = self.bin / "rm"
        recorder.write_text('#!/usr/bin/env bash\nprintf "%s\\n" "$@" >> "$TRACE_RM"\n',
                            encoding="utf-8")
        recorder.chmod(0o755)
        self.env = {**os.environ, "HOME": str(self.home),
                    "PATH": str(self.bin) + os.pathsep + os.environ["PATH"],
                    "TRACE_RM": str(self.trace), "BIOFEEDBACK_REMOVE_DATA": "1"}
        for name in ("BIOFEEDBACK_INSTALL_DIR", "BIOFEEDBACK_DATA_DIR", "BASH_ENV", "CDPATH"):
            self.env.pop(name, None)
        self.desktop = self.home / ".local/share/applications/biofeedback.desktop"
        self.installed = self.home / ".local/opt/biofeedback/sample"
        self.data = self.home / ".local/share/biofeedback/data/sample"
        for path in (self.desktop, self.installed, self.data):
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(b"synthetic")

    def invoke(self, *args, env=None):
        return subprocess.run(
            ["bash", str(SCRIPT), *args], env=self.env if env is None else env,
            cwd=self.home, input="USUŃ DANE POMIAROWE\n",
            text=True, capture_output=True, timeout=5,
        )

    def assert_no_changes(self):
        self.assertFalse(self.trace.exists())
        for path in (self.desktop, self.installed, self.data):
            self.assertEqual(b"synthetic", path.read_bytes())

    def test_help_never_calls_removal_even_when_data_removal_is_requested(self):
        for flag in ("-h", "--help"):
            with self.subTest(flag=flag):
                result = self.invoke(flag)
                self.assertEqual(0, result.returncode, result.stderr)
                self.assertIn("Użycie:", result.stdout)
                self.assertIn("osobnego potwierdzenia", result.stdout)
                self.assertNotIn("Usunąć trwale", result.stdout)
                self.assertEqual("", result.stderr)
                self.assert_no_changes()

    def test_unrecognized_or_extra_arguments_are_rejected_before_removal(self):
        for args in (("--dry-run",), ("--help", "extra"), ("",), ("--",), ("fixture",)):
            with self.subTest(args=args):
                result = self.invoke(*args)
                self.assertEqual(2, result.returncode, result.stderr)
                self.assertEqual("", result.stdout)
                self.assertIn("niczego nie usunięto", result.stderr)
                self.assert_no_changes()

    def test_default_invocation_still_requests_removal_of_app_and_shortcut_only(self):
        env = {**self.env, "BIOFEEDBACK_REMOVE_DATA": "0"}
        result = self.invoke(env=env)
        self.assertEqual(0, result.returncode, result.stderr)
        self.assertEqual(
            ["-rf", "--", str(self.installed.parent), "-f", "--", str(self.desktop)],
            self.trace.read_text(encoding="utf-8").splitlines(),
        )
        self.assertEqual(b"synthetic", self.data.read_bytes())


if __name__ == "__main__":
    unittest.main()
