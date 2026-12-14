#!/usr/bin/env python3
"""Test navigation keyboard sequences through ncurses and a private pseudo-terminal."""
import curses
import os
from pathlib import Path
import pty
import subprocess
import tempfile
import time


root = Path(__file__).resolve().parents[1]
text = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
start = text.index("        switch (key) {\n        case KEY_UP:")
end = text.index("        case KEY_LEFT:", start)
navigation = text[start:end]
default_start = text.index("        default:", end)
default_end = text.index("\n        }", default_start)
default_case = text[default_start:default_end]

fixture = r'''
#include <fstream>
#include <cstddef>
#include "tui/TuiModel.hpp"
#include <curses.h>

int main(int argc, char** argv)
{
    if (argc != 2) return 2;
    if (!initscr()) return 3;
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    wtimeout(stdscr, 2000);
    std::ofstream result(argv[1]);
    result << "ready" << std::endl;
    std::size_t selected = 0, active = 0;
    const int expectedKeys[] = {KEY_DOWN, KEY_END, KEY_UP, KEY_ENTER, KEY_HOME,
                                0, KEY_UP, KEY_DOWN, '\t', KEY_PPAGE, KEY_NPAGE};
    for (const int expected : expectedKeys) {
        const int key = getch();
        if (expected ? key != expected : key != 10 && key != 13) {
            result << "unexpected key " << key << std::endl;
            endwin();
            return 4;
        }
''' + navigation + default_case + r'''
        }
        result << selected << ' ' << active << std::endl;
    }
    endwin();
    return 0;
}
'''


def main():
    curses.setupterm(term="xterm")
    key_names = ("kcud1", "kend", "kcuu1", "kent", "khome", None, "kcuu1", "kcud1", "tab", "kpp", "knp")
    keys = [b"\t" if name == "tab" else curses.tigetstr(name) if name else b"\r" for name in key_names]
    assert all(keys), "xterm terminfo must define the selected navigation keys"
    expected = ["ready", "1 0", "6 0", "5 0", "5 5", "0 5", "0 0", "0 0", "1 0", "1 0", "1 0", "1 0"]
    with tempfile.TemporaryDirectory(prefix="biofeedback-tui-keypad-") as work:
        directory = Path(work)
        code = directory / "keys.cpp"
        binary = directory / "keys"
        result = directory / "navigation.txt"
        code.write_text(fixture, encoding="utf-8")
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
             "-I", str(root / "include"), str(code), str(root / "src/tui/TuiModel.cpp"),
             "-lncursesw", "-o", str(binary)], check=True, timeout=60,
        )
        master, slave = pty.openpty()
        try:
            proc = subprocess.Popen([str(binary), str(result)], stdin=slave, stdout=slave,
                                    stderr=slave, env={**os.environ, "TERM": "xterm"})
            try:
                deadline = time.monotonic() + 3
                while (not result.exists() or not result.stat().st_size) and proc.poll() is None:
                    if time.monotonic() >= deadline:
                        raise RuntimeError("the private terminal did not become ready")
                    time.sleep(0.01)
                if proc.poll() is None:
                    os.write(master, b"".join(keys))
                status = proc.wait(timeout=8)
                observed = result.read_text(encoding="utf-8").splitlines() if result.exists() else []
                assert status == 0 and observed == expected, f"unexpected navigation: {observed}"
            finally:
                if proc.poll() is None:
                    proc.kill()
                    proc.wait()
        finally:
            os.close(master)
            os.close(slave)
    print("Eleven terminal inputs, including Tab/Page Up/Page Down, preserved the expected selection and open module")


if __name__ == "__main__":
    main()
