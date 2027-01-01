#!/usr/bin/env python3
"""Check escape-prefixed navigation keys without starting Biofeedback."""
import curses
import json
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time


def child(screen, result):
    screen.timeout(1500)
    result.write_text("ready", encoding="utf-8")
    values = [screen.getch() for _ in range(3)]
    result.write_text(json.dumps(values), encoding="utf-8")


def main():
    source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(encoding="utf-8")
    assert "keypad(stdscr, TRUE)" in source and "case 27:" in source
    assert "case KEY_F(" not in source and "case KEY_BTAB" not in source
    curses.setupterm(term="xterm")
    sequences = (curses.tigetstr("kf1"), curses.tigetstr("kcbt"))
    assert all(seq and seq.startswith(b"\x1b") for seq in sequences)
    with tempfile.TemporaryDirectory(prefix="tui-key-fixture-") as directory:
        result = Path(directory) / "result"
        master, slave = pty.openpty()
        try:
            with subprocess.Popen([sys.executable, __file__, "--child", str(result)],
                                  stdin=slave, stdout=slave, stderr=slave,
                                  env={**os.environ, "TERM":"xterm", "ESCDELAY":"40"}) as proc:
                try:
                    end = time.monotonic() + 5
                    while not result.exists() or result.read_text(encoding="utf-8") != "ready":
                        assert proc.poll() is None and time.monotonic() < end, "PTY setup failed"
                        time.sleep(.01)
                    os.write(master, b"".join(sequences) + b"\x1b")
                    assert proc.wait(timeout=6) == 0
                    assert json.loads(result.read_text(encoding="utf-8")) == [
                        curses.KEY_F1, curses.KEY_BTAB, 27]
                finally:
                    if proc.poll() is None:
                        proc.kill()
        finally:
            os.close(slave)
            os.close(master)
    print("F1, Shift+Tab and standalone Esc stayed distinct in a private xterm PTY")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--child":
        curses.wrapper(child, Path(sys.argv[2]))
    else:
        main()
