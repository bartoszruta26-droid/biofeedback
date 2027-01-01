"""Verify panel colors and attribute cleanup in a real ncurses cell buffer."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
FIXTURE = r"""
#include <algorithm>
#include <cstdio>
#include <cwchar>
#include <curses.h>
#include <string>
#include "tui/SingleLineText.hpp"

@DRAW@

int main() {
    FILE* out=std::tmpfile();
    FILE* in=std::tmpfile();
    if (!out || !in) return 20;
    SCREEN* terminal=newterm("xterm",out,in);
    if (!terminal) return 21;
    int result=0;
    if (resizeterm(25,72)==ERR || !has_colors() || start_color()==ERR ||
        init_pair(2,COLOR_CYAN,COLOR_BLACK)==ERR ||
        init_pair(3,COLOR_YELLOW,COLOR_BLACK)==ERR) {
        result=22;
    } else {
        drawPanel(3,10,5,16,"Panel");
        const auto corner=mvinch(3,10);
        const auto rail=mvinch(3,11);
        const auto title=mvinch(3,12);
        drawText(9,10,"N");
        const auto next=mvinch(9,10);
        if (PAIR_NUMBER(corner)!=2 || PAIR_NUMBER(rail)!=2 ||
            (corner&A_BOLD) || (rail&A_BOLD)) result=31;
        else if ((title&A_CHARTEXT)!='P' || PAIR_NUMBER(title)!=3 ||
                 !(title&A_BOLD)) result=32;
        else if ((next&A_CHARTEXT)!='N' || PAIR_NUMBER(next)!=0 ||
                 (next&A_BOLD)) result=33;
    }
    endwin();
    delscreen(terminal);
    std::fclose(in);
    std::fclose(out);
    return result;
}
"""

class NcursesPanelAttributes(unittest.TestCase):
    def test_title_and_border_attributes_do_not_leak_to_next_text(self):
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("// Caller holds live.mutex.", start)
        with TemporaryDirectory() as work:
            source = Path(work) / "panel.cpp"
            output = source.with_suffix("")
            source.write_text(FIXTURE.replace("@DRAW@", main[start:end]), encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17",
                            "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "include"),
                            str(source), "-o", str(output), "-lncursesw"],
                           check=True, timeout=30)
            result = subprocess.run([str(output)], capture_output=True, timeout=5,
                                    env={**os.environ, "LINES": "25", "COLUMNS": "72"})
            self.assertEqual(result.returncode, 0,
                             {20: "temporary terminal streams unavailable",
                              21: "xterm terminfo unavailable", 22: "palette unavailable",
                              31: "border style", 32: "title style",
                              33: "style leaked into next write"}.get(result.returncode))


if __name__ == "__main__":
    unittest.main()
