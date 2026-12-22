"""Exercise the existing TUI key sequence with the tmux-256color profile."""
from pathlib import Path
import runpy
import shutil
import subprocess
import unittest


class TmuxProfileNavigationTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("infocmp"), "terminfo inspection unavailable")
    def test_application_mode_keys_from_tmux_profile(self):
        profile = "tmux-256color"
        info = subprocess.run(["infocmp", profile], check=False, capture_output=True, timeout=5)
        if info.returncode:
            self.skipTest("tmux-256color terminfo not installed")
        existing = Path(__file__).with_name("tui_keypad_pty_regression.py")
        # Reuse the production C++ dispatch fixture. run_terminal configures
        # terminfo once and itself opens a private PTY; no tmux server is needed.
        runpy.run_path(str(existing))["run_terminal"](profile)
