#!/usr/bin/env python3
"""Verify ncurses resize and navigation input in a private terminal, without the app."""
import curses
import fcntl
import os
from pathlib import Path
import pty
import re
import signal
import struct
import sys
import subprocess
import tempfile
import termios
import time

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
TIMEOUT = int(re.search(r"\btimeout\((\d+)\);", SOURCE).group(1))

def probe(log_path):
    def run(screen):
        screen.keypad(True)
        screen.timeout(TIMEOUT)
        with log_path.open("w", encoding="utf-8", buffering=1) as log:
            def record(label):
                rows, cols = screen.getmaxyx()
                print(f"{label} {rows} {cols}", file=log)
            record("ready")
            accepted = 0
            for _ in range(24):
                key = screen.getch()
                if key == curses.ERR:
                    continue
                record({curses.KEY_RESIZE:"resize", curses.KEY_DOWN:"down"}.get(key, "other"))
                accepted += 1
                if accepted == 3:
                    return 0
        return 4
    return curses.wrapper(run)


def set_size(fd, rows, cols):
    fcntl.ioctl(fd, termios.TIOCSWINSZ, struct.pack("HHHH", rows, cols, 0, 0))


def await_line(proc, log, expected, index):
    deadline = time.monotonic() + 3
    while time.monotonic() < deadline:
        lines = log.read_text().splitlines() if log.exists() else []
        if len(lines) > index and lines[index] == expected:
            return
        if len(lines) > index and lines[index] and lines[index] != expected:
            raise AssertionError((expected, lines))
        if proc.poll() is not None:
            break
        time.sleep(0.01)
    raise AssertionError(f"missing terminal observation: {expected}")


def main():
    curses.setupterm(term="xterm")
    down = curses.tigetstr("kcud1")
    assert down, "xterm terminfo has no down key"
    with tempfile.TemporaryDirectory(prefix="biofeedback-tui-winch-") as temp:
        work = Path(temp)
        log = work / "log"
        master, slave = pty.openpty()
        try:
            set_size(slave, 25, 72)
            env = {key:value for key,value in os.environ.items() if key not in {"LINES","COLUMNS"}}
            proc = subprocess.Popen([sys.executable, __file__, "--probe", str(log)], stdin=slave,
                                    stdout=slave, stderr=slave, env={**env, "TERM": "xterm"})
            try:
                await_line(proc, log, "ready 25 72", 0)
                set_size(slave, 24, 71)
                proc.send_signal(signal.SIGWINCH)
                await_line(proc, log, "resize 24 71", 1)
                os.write(master, down)
                await_line(proc, log, "down 24 71", 2)
                set_size(slave, 25, 72)
                proc.send_signal(signal.SIGWINCH)
                await_line(proc, log, "resize 25 72", 3)
                assert proc.wait(timeout=2) == 0
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait(timeout=2)
        finally:
            os.close(master)
            os.close(slave)
    print("Two resize events and one Down input were distinguished with exact dimensions")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2])))
    main()
