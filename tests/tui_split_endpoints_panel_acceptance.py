#!/usr/bin/env python3
"""Check split endpoint keys change selection, not the opened TUI panel."""
import curses
import os
from pathlib import Path
import pty
import subprocess
import sys
import tempfile
import time

from tui_horizontal_burst_pty_regression import SOURCE, probe, wait_for


def read_terminal(log, end, home):
    master, slave = pty.openpty()
    child = None
    try:
        child = subprocess.Popen(
            [sys.executable, __file__, "--probe", str(log)],
            stdin=slave, stdout=slave, stderr=slave,
            env={"TERM": "xterm", "ESCDELAY": "350", "PATH": os.defpath},
        )
        expected = ["ready"]
        wait_for(log, child, expected)
        for sequence, key, with_enter in (
            (end, curses.KEY_END, False),
            (home, curses.KEY_HOME, False),
            (end, curses.KEY_END, True),
        ):
            assert sequence.startswith(b"\x1b") and len(sequence) > 1
            os.write(master, sequence[:1])
            time.sleep(0.030)
            assert log.read_text().splitlines() == expected
            os.write(master, sequence[1:] + (b"\r" if with_enter else b""))
            expected.append(str(key))
            if with_enter:
                # The app accepts either CR or LF as Enter.
                deadline = time.monotonic() + 3
                while time.monotonic() < deadline:
                    got = log.read_text().splitlines()
                    if len(got) >= 5:
                        assert got[:-1] == expected and got[-1] in ("10", "13"), got
                        expected = got
                        break
                    if child.poll() is not None:
                        raise AssertionError(got)
                    time.sleep(0.010)
                else:
                    raise AssertionError("Enter did not arrive after End")
            else:
                wait_for(log, child, expected)
        assert child.wait(timeout=2) == 0
        assert log.read_text().splitlines() == expected
        return [int(key) for key in expected[1:]]
    finally:
        if child is not None and child.poll() is None:
            child.kill()
            child.wait(timeout=2)
        os.close(slave)
        os.close(master)


def build_dispatch(folder):
    source = SOURCE.read_text(encoding="utf-8")
    assert "keypad(stdscr, TRUE)" in source
    begin = source.index("        switch (key) {\n        case KEY_UP:")
    finish = source.index("        case KEY_LEFT:", begin)
    cases = source[begin:finish]
    # ncurses constants are supplied by the same runtime as the PTY probe.
    keys = ("UP", "DOWN", "HOME", "END", "ENTER")
    defines = "".join(f"constexpr int KEY_{key} = {getattr(curses, 'KEY_' + key)};\n"
                      for key in keys)
    fixture = ('#include <iostream>\n#include "tui/TuiModel.hpp"\n' + defines
               + 'int main() { std::size_t selected = 1, active = 1; int key;\n'
               + 'while (std::cin >> key) {\n' + cases
               + 'default: return 2; }\n'
               + "std::cout << selected << ' ' << active << '\\n'; } }\n")
    cpp = folder / "menu.cpp"
    binary = folder / "menu"
    cpp.write_text(fixture, encoding="utf-8")
    root = SOURCE.parents[2]
    subprocess.run(
        [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
         "-I", str(root / "include"), str(cpp), str(root / "src/tui/TuiModel.cpp"),
         "-o", str(binary)], check=True, timeout=30,
    )
    return binary


def main():
    curses.setupterm(term="xterm")
    end, home = curses.tigetstr("kend"), curses.tigetstr("khome")
    assert end and home and end != home
    with tempfile.TemporaryDirectory(prefix="biofeedback-split-endpoints-") as directory:
        folder = Path(directory)
        binary = build_dispatch(folder)
        for index in range(3):
            keys = read_terminal(folder / f"keys-{index}", end, home)
            result = subprocess.run(
                [str(binary)], input=" ".join(map(str, keys)), text=True,
                capture_output=True, check=True, timeout=5,
            )
            state = result.stdout.splitlines()
            assert state == ["6 1", "0 1", "6 1", "6 6"], state
    print("Three PTYs preserved the open panel through split Home/End until Enter.")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--probe":
        raise SystemExit(probe(Path(sys.argv[2]), True))
    main()
