#!/usr/bin/env python3
"""Check Enter decoding with ncurses' screen terminfo, not a live multiplexer."""
import curses
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/tui/main.cpp"


def probe(report, expected):
    def read(screen):
        screen.keypad(True)
        screen.timeout(100)
        with report.open("w", encoding="ascii", buffering=1) as out:
            print("ready", file=out)
            remaining = expected
            end = time.monotonic() + 6
            while remaining and time.monotonic() < end:
                key = screen.getch()
                if key != curses.ERR:
                    print(key, file=out)
                    remaining -= 1
            return 0 if not remaining else 1

    return curses.wrapper(read)


class ScreenEnterTests(unittest.TestCase):
    def test_screen_return_and_linefeed_and_optional_numeric_enter(self):
        switch = SOURCE.read_text(encoding="utf-8").split("        case KEY_ENTER:", 1)[1]
        self.assertIn("case 10:", switch.split("case KEY_LEFT:", 1)[0])
        self.assertIn("case 13: active = selected; break;", switch.split("case KEY_LEFT:", 1)[0])
        curses.setupterm(term="screen")
        keypad_enter = curses.tigetstr("kent")
        # Some screen terminfo entries do not advertise a distinct keypad Enter.
        keys = [b"\r", b"\n"]
        if keypad_enter and keypad_enter not in keys:
            keys.append(keypad_enter)

        with tempfile.TemporaryDirectory() as work:
            report = Path(work) / "keys.txt"
            master, slave = pty.openpty()
            try:
                env = {**os.environ, "TERM": "screen", "ESCDELAY": "100"}
                with subprocess.Popen([sys.executable, __file__, "--probe", str(report), str(len(keys))],
                                      stdin=slave, stdout=slave, stderr=slave, env=env) as child:
                    try:
                        def wait_for_length(length):
                            lines = []
                            until = time.monotonic() + 2
                            while time.monotonic() < until:
                                lines = report.read_text(encoding="ascii").splitlines() if report.exists() else []
                                if len(lines) >= length:
                                    self.assertEqual(len(lines), length)
                                    return lines
                                if child.poll() is not None:
                                    break
                                time.sleep(0.01)
                            self.fail(f"Expected {length} probe records, received {lines!r}")

                        self.assertEqual(wait_for_length(1), ["ready"])
                        for index, sequence in enumerate(keys, start=2):
                            os.write(master, sequence)
                            value = int(wait_for_length(index)[-1])
                            if index == 4:
                                self.assertEqual(value, curses.KEY_ENTER)
                            else:
                                self.assertIn(value, (10, 13))
                        self.assertEqual(child.wait(timeout=2), 0)
                    finally:
                        if child.poll() is None:
                            child.kill()
                            child.wait(timeout=2)
            finally:
                os.close(master)
                os.close(slave)


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2]), int(sys.argv[3])))
    unittest.main()
