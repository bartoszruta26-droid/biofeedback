#!/usr/bin/env python3
"""Check Ctrl+Home/End on a private terminal and in the extracted menu switch."""
import curses
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time


ROOT = Path(__file__).resolve().parents[1]
TERM = "xterm-256color"
CAPS = ("kcud1", "kent", "kcud1", "kHOM5", "kEND5", "khome", "kend")


def receive(screen, result):
    screen.keypad(True)
    screen.timeout(3000)
    with Path(result).open("w", encoding="utf-8", buffering=1) as output:
        print("ready", file=output)
        for _ in CAPS:
            print(screen.getch(), file=output)


def read_keys(result):
    curses.setupterm(term=TERM)
    keys = [curses.tigetstr(cap) for cap in CAPS]
    assert all(keys), f"{TERM} lacks one of the requested capabilities"
    master, slave = pty.openpty()
    try:
        child = subprocess.Popen([sys.executable, __file__, str(result)],
                                 stdin=slave, stdout=slave, stderr=slave,
                                 env={**os.environ, "TERM": TERM})
        try:
            deadline = time.monotonic() + 5
            while (not result.exists() or not result.stat().st_size) and child.poll() is None:
                assert time.monotonic() < deadline, "private terminal was not ready"
                time.sleep(0.01)
            assert result.read_text(encoding="utf-8").startswith("ready\n")
            os.write(master, b"".join(keys))
            assert child.wait(timeout=8) == 0
            return [int(part) for part in result.read_text(encoding="utf-8").splitlines()[1:]]
        finally:
            if child.poll() is None:
                child.kill()
                child.wait()
    finally:
        os.close(master)
        os.close(slave)


def main():
    main_source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
    start = main_source.index("        switch (key) {\n        case KEY_UP:")
    end = main_source.index("        case KEY_LEFT:", start)
    default = main_source.index("        default:", end)
    closing = main_source.index("\n        }", default)
    code = main_source[start:end] + main_source[default:closing] + "\n}"
    with tempfile.TemporaryDirectory() as work:
        folder = Path(work)
        observed = read_keys(folder / "keystrokes")
        assert len(observed) == len(CAPS)
        assert observed[:3] == [curses.KEY_DOWN, curses.KEY_ENTER, curses.KEY_DOWN], observed
        assert observed[5:] == [curses.KEY_HOME, curses.KEY_END], observed
        assert all(key > 255 for key in observed[3:5]), observed
        assert observed[3] != observed[4] and not (set(observed[3:5]) & set(observed[:3] + observed[5:])), observed

        source = folder / "switch.cpp"
        binary = folder / "switch"
        keys = ("KEY_UP", "KEY_DOWN", "KEY_HOME", "KEY_END", "KEY_ENTER")
        constants = "".join(f"#define {key} {getattr(curses, key)}\n" for key in keys)
        source.write_text('#include <iostream>\n#include "tui/TuiModel.hpp"\n' + constants
                          + 'int main() { std::size_t selected=0, active=0; int key=0;\n'
                          + 'while(std::cin >> key) {\n' + code
                          + '\nstd::cout << selected << " " << active << "\\n"; }}\n',
                          encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-I", str(ROOT / "include"),
                        str(source), str(ROOT / "src/tui/TuiModel.cpp"), "-o", str(binary)],
                       check=True, timeout=30)
        dispatch = subprocess.run([str(binary)], input="\n".join(map(str, observed)) + "\n",
                                  capture_output=True, text=True, check=True, timeout=5)
        expected = ["1 0", "1 1", "2 1", "2 1", "2 1", "0 1", "6 1"]
        assert dispatch.stdout.splitlines() == expected, f"unexpected menu state: {dispatch.stdout}"
        print("Seven private terminal inputs: ordinary endpoints move selection; Ctrl variants do not.")


if __name__ == "__main__":
    if len(sys.argv) == 2:
        curses.wrapper(receive, sys.argv[1])
    else:
        main()
