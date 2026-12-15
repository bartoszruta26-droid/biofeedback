#!/usr/bin/env python3
"""Distinguish an idle TUI key read from Escape in a private terminal."""
import curses
import os
from pathlib import Path
import pty
import re
import subprocess
import sys
import tempfile
import time


def read_keys(screen, report, timeout):
    screen.keypad(True)
    screen.timeout(timeout)
    idle = screen.getch()
    pending = report.with_suffix(".pending")
    pending.write_text(str(idle), encoding="ascii")
    pending.replace(report.with_suffix(".idle"))
    # Give the parent ample time to deliver input after the observed idle read.
    screen.timeout(3000)
    report.write_text(str(screen.getch()), encoding="ascii")


def main(key=b"\x1b"):
    source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(encoding="utf-8")
    timeout = re.search(r"(?m)^    timeout\((\d+)\);$", source)
    assert timeout and int(timeout[1]) > 0, "TUI must use a bounded key read"
    assert "case 27:" in source and "key != ERR" in source
    with tempfile.TemporaryDirectory(prefix="tui-idle-") as directory:
        report = Path(directory) / "results"
        idle = report.with_suffix(".idle")
        master, slave = pty.openpty()
        try:
            with subprocess.Popen(
                [sys.executable, __file__, "--child", str(report), timeout[1]],
                stdin=slave, stdout=slave, stderr=slave,
                env={**os.environ, "TERM": "xterm", "ESCDELAY": "40"},
            ) as proc:
                try:
                    deadline = time.monotonic() + int(timeout[1]) / 1000 + 4
                    while not idle.exists():
                        assert proc.poll() is None and time.monotonic() < deadline, "idle read did not complete"
                        time.sleep(0.01)
                    assert int(idle.read_text(encoding="ascii")) == curses.ERR
                    os.write(master, key)
                    assert proc.wait(timeout=5) == 0
                    assert int(report.read_text(encoding="ascii")) == 27, "expected literal Escape"
                finally:
                    if proc.poll() is None:
                        proc.kill()
        finally:
            os.close(slave)
            os.close(master)
    print("Timed-out read returned ERR; the next literal Escape returned 27")


if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "--child":
        curses.wrapper(read_keys, Path(sys.argv[2]), int(sys.argv[3]))
    else:
        main()
