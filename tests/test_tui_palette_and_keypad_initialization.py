"""Check the TUI startup input mode with and without color support."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class TuiPaletteAndKeypadInitialization(unittest.TestCase):
    def test_optional_colors_do_not_change_keypad_initialization(self):
        src = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(
            encoding="utf-8")
        start = src.index("    initscr();\n")
        end = src.index("    if (LINES < kMinimumRows", start)
        initialization = src[start:end]
        fixture = r'''
#include <cassert>
#include <string>
#include <vector>

struct Window {};
Window window;
Window* stdscr = &window;
using Calls = std::vector<std::string>;
Calls calls;
bool colors;
constexpr bool TRUE = true;
constexpr int COLOR_WHITE = 7, COLOR_BLUE = 4, COLOR_CYAN = 6, COLOR_YELLOW = 3;

void initscr() { calls.push_back("open"); }
bool has_colors() { calls.push_back("colors?"); return colors; }
void start_color() { calls.push_back("color-on"); }
void use_default_colors() { calls.push_back("color-default"); }
void init_pair(int pair, int foreground, int background) {
    assert((pair==1 && foreground==COLOR_WHITE && background==COLOR_BLUE) ||
           (pair==2 && foreground==COLOR_CYAN && background==-1) ||
           (pair==3 && foreground==COLOR_YELLOW && background==-1));
    calls.push_back("pair:" + std::to_string(pair));
}
void cbreak() { calls.push_back("cbreak"); }
void noecho() { calls.push_back("noecho"); }
void keypad(Window* target, bool active) {
    assert(target == stdscr && active);
    calls.push_back("keypad");
}
void curs_set(int value) { assert(value == 0); calls.push_back("cursor"); }
void timeout(int value) { assert(value == 250); calls.push_back("timeout"); }

void startTuiInput() {
''' + initialization + r'''}

int main() {
    colors = false;
    startTuiInput();
    assert((calls==Calls{"open","colors?","cbreak","noecho","keypad","cursor","timeout"}));
    calls.clear();
    colors = true;
    startTuiInput();
    assert((calls==Calls{"open","colors?","color-on","color-default","pair:1","pair:2","pair:3",
                        "cbreak","noecho","keypad","cursor","timeout"}));
}
'''
        with tempfile.TemporaryDirectory() as work:
            unit = Path(work) / "fixture.cpp"
            binary = unit.with_suffix("")
            unit.write_text(fixture, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", str(unit), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([str(binary)], check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
