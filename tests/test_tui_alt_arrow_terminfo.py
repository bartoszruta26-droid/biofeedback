"""Verify Alt-arrow decoding in a private xterm-compatible pseudo-terminal."""
import json
import os
from pathlib import Path
import pty
import re
import subprocess
import sys
import tempfile
import time
import unittest

import curses

TERM = "xterm-256color"
PAIRS = [("kUP3", "kUP3"), ("kDN3", "kDN3"), ("kLFT3", "kLFT3"),
         ("kRIT3", "kRIT3"), ("kcuu1", "KEY_UP"), ("kcud1", "KEY_DOWN")]


def read_keys(screen, ready, result, count):
    screen.keypad(True)
    screen.timeout(2000)
    ready.touch()
    events = []
    for _ in range(count):
        code = screen.getch()
        events.append([code, curses.keyname(code).decode("ascii")])
    result.write_text(json.dumps(events), encoding="utf-8")


class AltArrowTerminfo(unittest.TestCase):
    def test_alt_arrows_are_not_plain_navigation_or_escape(self):
        curses.setupterm(term=TERM)
        sequences = [curses.tigetstr(cap) for cap, _ in PAIRS]
        if not all(sequences):
            self.skipTest("Terminfo does not advertise the extended xterm keys")
        with tempfile.TemporaryDirectory() as work:
            ready, result = (Path(work) / name for name in ("ready", "events"))
            master, slave = pty.openpty()
            try:
                with subprocess.Popen(
                    [sys.executable, __file__, "--read-keys", str(ready), str(result)],
                    stdin=slave, stdout=slave, stderr=slave,
                    env={**os.environ, "TERM": TERM, "ESCDELAY": "100"},
                ) as child:
                    try:
                        deadline = time.monotonic() + 4
                        while not ready.exists() and child.poll() is None:
                            self.assertLess(time.monotonic(), deadline, "PTY not ready")
                            time.sleep(0.01)
                        self.assertTrue(ready.exists(), "curses did not initialize")
                        os.write(master, b"".join(sequences))
                        self.assertEqual(child.wait(timeout=7), 0)
                    finally:
                        if child.poll() is None:
                            child.kill()
            finally:
                os.close(master)
                os.close(slave)
            observed = json.loads(result.read_text(encoding="utf-8"))

        self.assertEqual([name for _, name in observed], [name for _, name in PAIRS])
        source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(
            encoding="utf-8")
        start = source.index("        switch (key) {\n        case KEY_UP:")
        end = source.index("\n        }", source.index("        default:", start))
        switch = source[start:end]
        for code, name in observed[:4]:
            self.assertGreater(code, 255, name)
            self.assertNotRegex(switch, rf"\bcase\s+(?:{code}|{name})\s*:")
        self.assertRegex(switch, r"\bdefault:\s*break;")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--read-keys":
        curses.wrapper(read_keys, Path(sys.argv[2]), Path(sys.argv[3]), len(PAIRS))
    else:
        unittest.main()
