#!/usr/bin/env python3
"""Distinguish a burst of horizontal arrow keys from a deliberate Escape."""
import curses
import os
from pathlib import Path
import pty
import re
import subprocess
import sys
import tempfile
import time

SOURCE = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp")


def probe(log, keypad):
    timeout = int(re.search(r"\btimeout\((\d+)\);", SOURCE.read_text()).group(1))

    def read(screen):
        screen.keypad(keypad)
        screen.timeout(timeout)
        with log.open("w", buffering=1) as out:
            print("ready", file=out)
            deadline = time.monotonic() + 6
            count = 0
            while time.monotonic() < deadline and count < 4:
                key = screen.getch()
                if key != curses.ERR:
                    print(key, file=out)
                    count += 1
            return 0 if count == 4 else 3

    return curses.wrapper(read)


def wait_for(log, proc, expected):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        got = log.read_text().splitlines() if log.exists() else []
        if got[:len(expected)] == expected and len(got) >= len(expected):
            return
        if any(x != y for x, y in zip(got, expected)) or proc.poll() is not None:
            raise AssertionError((expected, got))
        time.sleep(0.01)
    raise AssertionError(("no terminal response", expected))


def scenario(log, term, left, right):
    master, slave = pty.openpty()
    try:
        child = subprocess.Popen(
            [sys.executable, __file__, "--probe", str(log)],
            stdin=slave, stdout=slave, stderr=slave,
            env={"TERM": term, "ESCDELAY": "100", "PATH": "/usr/bin:/bin"},
        )
        try:
            names = ["ready"]
            wait_for(log, child, names)
            os.write(master, left + right)
            names += [str(curses.KEY_LEFT), str(curses.KEY_RIGHT)]
            wait_for(log, child, names)
            os.write(master, b"\x1b")
            names.append("27")
            wait_for(log, child, names)
            os.write(master, left)
            names.append(str(curses.KEY_LEFT))
            wait_for(log, child, names)
            assert child.wait(timeout=2) == 0
            assert log.read_text().splitlines() == names
        finally:
            if child.poll() is None:
                child.kill()
                child.wait(timeout=2)
    finally:
        os.close(master)
        os.close(slave)


def main():
    assert re.search(r"\bkeypad\(stdscr,\s*(?:TRUE|true)\)", SOURCE.read_text())
    # Exercise SS3 in xterm and CSI in the Linux console profile.
    profiles = {
        "xterm": (b"\x1bOD", b"\x1bOC"),
        "linux": (b"\x1b[D", b"\x1b[C"),
    }
    with tempfile.TemporaryDirectory(prefix="biofeedback-horizontal-") as temp:
        for term, (left, right) in profiles.items():
            for i in range(3):
                scenario(Path(temp) / f"{term}-{i}", term, left, right)
            print(f"{term}: 3 PTYs distinguished LEFT, RIGHT, Escape and LEFT")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2]), True))
    main()
