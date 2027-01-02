#!/usr/bin/env python3
"""Check TUI resize rendering with a private ncurses buffer; no app or devices."""
import os
from pathlib import Path
import re
import subprocess
import tempfile


root = Path(__file__).resolve().parents[1]
source = (root / "src/tui/main.cpp").read_text(encoding="utf-8")


def extract(signature):
    start = source.index(signature)
    return source[start:source.index("\n}\n", start) + 2]


minimum = "\n".join(
    re.search(rf"^constexpr int {name} = \d+;", source, re.MULTILINE).group()
    for name in ("kMinimumRows", "kMinimumColumns")
)
fixture = r'''
#include <algorithm>
#include <clocale>
#include <cwchar>
#include <cstdio>
#include <stdexcept>
#include <string>
#include <vector>
#include "tui/TuiModel.hpp"
#include "tui/SingleLineText.hpp"
#include <curses.h>

namespace sensor { struct SerialCommunication {}; }
struct LiveData {};
struct QStringList {};
int panelCalls = 0;
std::vector<tui::Screen> renderedModules;
void drawPanel(int, int, int, int, const char*) { ++panelCalls; }
void drawModule(tui::Screen id, const sensor::SerialCommunication&,
                const std::vector<std::string>&, std::size_t, const LiveData&,
                const std::vector<std::string>&, const QStringList&, bool)
{
    renderedModules.push_back(id);
}
''' + minimum + "\n" + extract("std::size_t prefixBytesForColumns(") + "\n" + extract("void drawText(") + "\n" + extract("void draw(std::size_t") + r'''

std::string readRow(int row)
{
    std::string text;
    for (int col = 0; col < COLS; ++col)
        text += static_cast<char>(mvinch(row, col) & A_CHARTEXT);
    return text;
}

void expect(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

int main()
{
    std::setlocale(LC_ALL, "");
    FILE* input = std::tmpfile();
    FILE* output = std::tmpfile();
    if (!input || !output) return 2;
    SCREEN* terminal = newterm("xterm", output, input);
    if (!terminal) return 2;
    set_term(terminal);
    int status = 0;
    try {
        struct Case { int rows, cols; bool large, warning; };
        for (const Case c : {Case{25, 72, true, false}, {25, 71, false, false},
                             {24, 72, false, true}, {24, 71, false, false},
                             {25, 72, true, true}}) {
            expect(resizeterm(c.rows, c.cols) != ERR, "terminal resize failed");
            panelCalls = 0;
            renderedModules.clear();
            draw(5, 3, {}, {}, 0, {}, {}, {}, false, c.warning ? "synthetic warning" : "");
            if (!c.large) {
                expect(panelCalls == 0 && renderedModules.empty(), "module shown below the minimum");
                expect(readRow(0).find("72 x 25") != std::string::npos, "resize guidance missing");
                expect(readRow(1).find("Q/Esc") != std::string::npos, "exit guidance missing");
                expect((readRow(2).find("Dane oczekuja.") != std::string::npos) == c.warning,
                       "pending warning not reflected in the narrow view");
                expect(readRow(LINES - 4).find("HOME/END") == std::string::npos,
                       "normal footer leaked into narrow view");
            } else {
                expect(panelCalls == 1 && renderedModules == std::vector<tui::Screen>{tui::Screen::Training},
                       "the open module was not restored");
                expect(readRow(10).substr(3, 4) == ">   " && readRow(8).substr(3, 4) == "  * ",
                       "highlighted and open modules did not keep separate markers");
                expect(readRow(LINES - 4).find("HOME/END") != std::string::npos,
                       "normal navigation footer not restored");
                expect(readRow(LINES - 3).find(tui::TuiModel::moduleHint(tui::Screen::Training))
                       != std::string::npos, "training shortcuts not restored");
            }
        }
        std::puts("Five ncurses render cases passed");
    } catch (const std::exception& e) {
        std::fprintf(stderr, "%s\n", e.what());
        status = 1;
    }
    endwin();
    delscreen(terminal);
    std::fclose(input);
    std::fclose(output);
    return status;
}
'''

with tempfile.TemporaryDirectory(prefix="biofeedback-tui-resize-") as work:
    directory = Path(work)
    code = directory / "resize.cpp"
    binary = directory / "resize"
    code.write_text(fixture, encoding="utf-8")
    subprocess.run(
        [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
         "-I", str(root / "include"), str(code), str(root / "src/tui/TuiModel.cpp"),
         "-lncursesw", "-o", str(binary)], check=True, timeout=60,
    )
    subprocess.run([str(binary)], check=True, timeout=15)
