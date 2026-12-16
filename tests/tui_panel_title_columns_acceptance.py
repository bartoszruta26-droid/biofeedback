"""Compose the actual panel and title rendering code with terminal stubs."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include "tui/SingleLineText.hpp"
#include <algorithm>
#include <cassert>
#include <clocale>
#include <cwchar>
#include <string>

constexpr int LINES=25, COLS=72, A_BOLD=128;
constexpr int ACS_HLINE=1, ACS_VLINE=2, ACS_ULCORNER=3, ACS_URCORNER=4;
constexpr int ACS_LLCORNER=5, ACS_LRCORNER=6;
int row=-1, col=-1, titleCalls=0;
std::string captured;
int COLOR_PAIR(int n){return n;}
void attron(int){}
void attroff(int){}
void mvaddch(int,int,int){}
void mvhline(int,int,int,int){}
void mvvline(int,int,int,int){}
int mvaddnstr(int y,int x,const char* text,int bytes){
    ++titleCalls; row=y; col=x; captured.assign(text,bytes); return 0;
}

@SOURCE@

int main(){
    assert(std::setlocale(LC_CTYPE,"C.UTF-8") || std::setlocale(LC_CTYPE,"C.utf8"));
    auto expect = [](int width,const char* title,const char* text){
        const int before=titleCalls;
        const int left=COLS-width;
        drawPanel(2,left,4,width,title);
        if(*text=='\0'){
            assert(titleCalls==before);
        } else {
            assert(titleCalls==before+1);
            assert(row==2 && col==left+2 && captured==text);
        }
    };
    expect(4,"A","");
    expect(5,u8"éZ",u8"é");
    expect(5,u8"界Z","");
    expect(6,u8"界Z",u8"界");
    expect(7,"A\nBZ","A B");
}
"""


class PanelTitleColumns(unittest.TestCase):
    def test_composed_title_keeps_clearance_before_the_right_corner(self):
        text = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = text.index("std::size_t prefixBytesForColumns(")
        end = text.index("// Caller holds live.mutex.", start)
        with TemporaryDirectory() as tmp:
            source = Path(tmp) / "fixture.cpp"
            binary = source.with_suffix("")
            source.write_text(HARNESS.replace("@SOURCE@", text[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), str(source), "-o", str(binary)],
                           check=True, timeout=30)
            subprocess.run([str(binary)], cwd=tmp, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
