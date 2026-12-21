#!/usr/bin/env python3
"""Replay real PTY dimensions and confirmation keys through the TUI menu guard."""
import curses
import os
from pathlib import Path
import pty
import re
import signal
import subprocess
import sys
import tempfile

from tui_resize_key_event_regression import await_line, set_size

ROOT = Path(__file__).resolve().parents[1]


def probe(path):
    def observe(screen):
        screen.keypad(True)
        screen.timeout(2000)
        with path.open("w", encoding="utf-8", buffering=1) as log:
            def record(label):
                rows, cols = screen.getmaxyx()
                print(label, rows, cols, file=log)
            record("ready")
            for _ in range(5):
                key = screen.getch()
                record({curses.KEY_RESIZE: "resize", curses.KEY_DOWN: "down",
                        curses.KEY_ENTER: "enter", 10: "enter", 13: "enter"}.get(key, "other"))
        return 0
    return curses.wrapper(observe)


def terminal(log):
    curses.setupterm(term="xterm")
    down = curses.tigetstr("kcud1")
    assert down
    master, slave = pty.openpty()
    child = None
    try:
        set_size(slave, 25, 72)
        child = subprocess.Popen([sys.executable, __file__, "--probe", str(log)],
                                 stdin=slave, stdout=slave, stderr=slave,
                                 env={"TERM": "xterm", "PATH": os.defpath})
        expected = ["ready 25 72", "down 25 72", "resize 25 71", "enter 25 71",
                    "resize 25 72", "enter 25 72"]
        await_line(child, log, expected[0], 0)
        os.write(master, down)
        await_line(child, log, expected[1], 1)
        set_size(slave, 25, 71)
        child.send_signal(signal.SIGWINCH)
        await_line(child, log, expected[2], 2)
        os.write(master, b"\r")
        await_line(child, log, expected[3], 3)
        set_size(slave, 25, 72)
        child.send_signal(signal.SIGWINCH)
        await_line(child, log, expected[4], 4)
        os.write(master, b"\r")
        await_line(child, log, expected[5], 5)
        assert child.wait(timeout=2) == 0
        lines = log.read_text(encoding="utf-8").splitlines()
        assert lines == expected, lines
        return lines[1:]
    finally:
        if child is not None and child.poll() is None:
            child.kill()
            child.wait(timeout=2)
        os.close(slave)
        os.close(master)


def replay(folder, history):
    source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
    limits = re.findall(r"constexpr int kMinimum(?:Rows|Columns) = \d+;", source)
    assert len(limits) == 2
    after = source.index("int key = getch();") + len("int key = getch();")
    guard_end = source.index("        if (key != ERR", after)
    begin = source.index("        switch (key) {\n        case KEY_UP:", guard_end)
    end = source.index("        case KEY_LEFT:", begin)
    fixture = r'''
#include <iostream>
#include "tui/TuiModel.hpp"
constexpr int ERR=-1, KEY_UP=259, KEY_DOWN=258, KEY_HOME=262,
              KEY_END=360, KEY_ENTER=343;
int main() {
    int key, LINES, COLS;
    std::size_t selected=0, active=0;
    while (std::cin >> key >> LINES >> COLS) {
        bool discardArmed=false;
''' + source[after:guard_end] + source[begin:end] + r'''
        default: break;
        }
        (void)discardArmed;
        std::cout << selected << ' ' << active << '\n';
    }
}
'''
    cpp, binary = folder / "replay.cpp", folder / "replay"
    cpp.write_text("\n".join(limits) + "\n" + fixture, encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    "-I", ROOT / "include", cpp, ROOT / "src/tui/TuiModel.cpp", "-o", binary],
                   check=True, timeout=30)
    key_codes = {"down": 258, "enter": 13, "resize": 410}
    trace = "\n".join(str(key_codes[line.split()[0]]) + " " + " ".join(line.split()[1:])
                      for line in history)
    result = subprocess.run([binary], input=trace, capture_output=True, text=True, check=True, timeout=5)
    assert result.stdout.splitlines() == ["1 0", "1 0", "1 0", "1 0", "1 1"], result.stdout


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2])))
    with tempfile.TemporaryDirectory(prefix="biofeedback-resize-enter-") as work:
        folder = Path(work)
        replay(folder, terminal(folder / "keys.txt"))
    print("Real resize trace: Enter opens the selection only after width is restored.")
