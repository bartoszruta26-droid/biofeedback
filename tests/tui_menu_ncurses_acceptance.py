#!/usr/bin/env python3
"""Exercise the actual TUI menu row drawing in a private ncurses buffer."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
draw_text = src[src.index("void drawText("):src.index("void drawPanel(")]
panel = src.split('drawPanel(3, 1, LINES - 7, 22, "MODULY");', 1)[1]
menu = panel.split("    drawModule(screens[active].id", 1)[0]
harness = r"""
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <ncurses.h>
#include "tui/TuiModel.hpp"
#include "tui/SingleLineText.hpp"
@DRAW_TEXT@
static void drawRows(std::size_t selected, std::size_t active) {
@ROWS@
}
int main() {
    FILE* output = std::tmpfile();
    FILE* input = std::tmpfile();
    if (!output || !input) return 2;
    SCREEN* terminal = newterm("xterm", output, input);
    if (!terminal) return 2;
    set_term(terminal);
    if (LINES < 25 || COLS < 72) return 2;

    // Do not initialize color pairs: both ASCII markers must still work.
    constexpr chtype emphasis = A_REVERSE | A_BOLD;
    bool ok = true;
    const auto count = tui::TuiModel::screenCount();
    for (std::size_t selected = 0; selected < count && ok; ++selected) {
        for (std::size_t active = 0; active < count && ok; ++active) {
            erase();
            drawRows(selected, active);
            for (std::size_t i = 0; i < count; ++i) {
                const int y = 5 + static_cast<int>(i);
                const chtype mark = mvinch(y, 3);
                const chtype open = mvinch(y, 5);
                const chtype first = mvinch(y, 7);
                const chtype wanted = i == selected ? emphasis : 0;
                if ((mark & A_CHARTEXT) != (i == selected ? '>' : ' ') ||
                    (open & A_CHARTEXT) != (i == active ? '*' : ' ') ||
                    (first & A_CHARTEXT) != static_cast<unsigned char>(tui::TuiModel::screens()[i].title[0]) ||
                    (mark & emphasis) != wanted || (open & emphasis) != wanted ||
                    (first & emphasis) != wanted) {
                    std::fprintf(stderr, "Incorrect menu row attributes: selected=%zu active=%zu row=%zu\n",
                                 selected, active, i);
                    ok = false;
                    break;
                }
            }
        }
    }
    endwin();
    delscreen(terminal);
    std::fclose(input);
    std::fclose(output);
    if (!ok) return 1;
    std::printf("ncurses menu buffer: %zu selection/active pairs passed\n", count * count);
}
"""
with tempfile.TemporaryDirectory(prefix="biofeedback-tui-menu-") as work:
    source = Path(work) / "probe.cpp"
    binary = Path(work) / "probe"
    source.write_text(harness.replace("@DRAW_TEXT@", draw_text).replace("@ROWS@", menu),
                      encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                    "-I" + str(root / "include"), str(source),
                    str(root / "src/tui/TuiModel.cpp"), "-lncursesw", "-o", str(binary)],
                   check=True, timeout=30)
    subprocess.run([str(binary)], env={**os.environ, "LINES": "25", "COLUMNS": "72", "LC_ALL": "C"},
                   check=True, timeout=10)
