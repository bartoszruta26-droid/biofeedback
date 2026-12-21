#!/usr/bin/env python3
"""Check that invalid drawing coordinates never reach ncurses."""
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

static int writes = 0;
static int checkedWrite(int y,int x,const char* text,int size) {
    ++writes;
    return mvaddnstr(y,x,text,size);
}
#ifdef mvaddnstr
#undef mvaddnstr
#endif
#define mvaddnstr checkedWrite
@DRAW@
#undef mvaddnstr

int main() {
    FILE* out=std::tmpfile();
    FILE* in=std::tmpfile();
    if (!out || !in) return 20;
    SCREEN* terminal=newterm("xterm",out,in);
    if (!terminal) return 21;
    int result=0;
    if (resizeterm(25,72)==ERR) {
        result=22;
    } else {
        mvaddch(1,1,'X');
        mvaddch(1,2,'Y');
        drawText(-1,1,"outside");
        drawText(LINES,1,"outside");
        drawText(1,-1,"outside");
        drawText(1,COLS,"outside");
        if (writes!=0) result=31;
        else if ((mvinch(1,1)&A_CHARTEXT)!='X' || (mvinch(1,2)&A_CHARTEXT)!='Y') result=32;
        else {
            drawText(1,1,"A",1);
            if (writes!=1 || (mvinch(1,1)&A_CHARTEXT)!='A' ||
                            (mvinch(1,2)&A_CHARTEXT)!='Y') result=33;
        }
    }
    endwin();
    delscreen(terminal);
    std::fclose(in);
    std::fclose(out);
    return result;
}
"""

class TuiDrawCoordinatesTests(unittest.TestCase):
    def test_outside_rows_and_columns_do_not_call_the_terminal_writer(self):
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("void drawPanel(", start)
        with TemporaryDirectory() as work:
            source = Path(work) / "probe.cpp"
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
                              21: "xterm terminfo unavailable", 22: "resize failed",
                              31: "writer received an invalid coordinate",
                              32: "neighbor is no longer intact",
                              33: "valid write did not affect just one cell"}.get(result.returncode))

if __name__ == "__main__":
    unittest.main()
