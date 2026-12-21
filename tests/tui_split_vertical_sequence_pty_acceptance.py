#!/usr/bin/env python3
"""Exercise split vertical key sequences and deliberate Escape on a private PTY."""
import curses
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time

from tui_horizontal_burst_pty_regression import SOURCE, probe, wait_for


def scenario(log, up, down, keypad):
    master, slave = pty.openpty()
    child = None
    try:
        child = subprocess.Popen(
            [sys.executable, __file__, "--probe", str(log), str(int(keypad))],
            stdin=slave, stdout=slave, stderr=slave,
            env={"TERM": "xterm", "ESCDELAY": "350", "PATH": os.defpath},
        )
        expected = ["ready"]
        wait_for(log, child, expected)
        for sequence, key in ((up, curses.KEY_UP), (down, curses.KEY_DOWN)):
            assert sequence.startswith(b"\x1b") and len(sequence) > 1
            os.write(master, sequence[:1])
            time.sleep(0.030)
            assert log.read_text().splitlines() == expected, "split prefix became a standalone key"
            os.write(master, sequence[1:])
            expected.append(str(key))
            wait_for(log, child, expected)

        os.write(master, b"\x1b")
        expected.append("27")
        wait_for(log, child, expected)
        os.write(master, up)
        expected.append(str(curses.KEY_UP))
        wait_for(log, child, expected)
        assert child.wait(timeout=2) == 0
        assert log.read_text().splitlines() == expected
    finally:
        if child is not None and child.poll() is None:
            child.kill()
            child.wait(timeout=2)
        os.close(slave)
        os.close(master)


def main():
    source = SOURCE.read_text(encoding="utf-8")
    assert "keypad(stdscr, TRUE)" in source
    curses.setupterm(term="xterm")
    up, down = curses.tigetstr("kcuu1"), curses.tigetstr("kcud1")
    assert up and down and up != down

    with tempfile.TemporaryDirectory(prefix="biofeedback-split-arrow-") as tmp:
        folder = Path(tmp)
        for index in range(3):
            scenario(folder / str(index), up, down, True)
        try:
            scenario(folder / "keypad-off", up, down, False)
        except AssertionError:
            pass
        else:
            raise AssertionError("disabled keypad decoding incorrectly passed")
    print("Three private PTYs decoded split Up and Down, a deliberate Escape, then another Up.")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2]), sys.argv[3] == "1"))
    main()
