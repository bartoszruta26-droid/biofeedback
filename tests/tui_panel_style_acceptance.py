"""Check panel title and border styles with isolated terminal drawing stubs."""
from pathlib import Path
import os
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>

constexpr int LINES=25, COLS=72, A_BOLD=1;
constexpr int ACS_HLINE=2, ACS_VLINE=3, ACS_ULCORNER=4, ACS_URCORNER=5,
              ACS_LLCORNER=6, ACS_LRCORNER=7;
constexpr int COLOR_PAIR(int n){ return 1 << (n+2); }
int attributes=0, borderCalls=0, titleCalls=0;
void attron(int mask){ attributes|=mask; }
void attroff(int mask){ attributes&=~mask; }
void mvhline(int,int,int,int){assert(attributes==COLOR_PAIR(2)); ++borderCalls;}
void mvvline(int,int,int,int){assert(attributes==COLOR_PAIR(2)); ++borderCalls;}
void mvaddch(int,int,int){assert(attributes==COLOR_PAIR(2)); ++borderCalls;}
void drawText(int,int,const char* title,int){
    assert(title[0]=='F');
    assert(attributes==(A_BOLD|COLOR_PAIR(3)));
    ++titleCalls;
}

@DRAW@

int main() {
    drawPanel(3,1,8,22,"Fikcja");
    assert(attributes == 0 && borderCalls == 8 && titleCalls == 1);
    drawPanel(13,25,5,12,"Fikcja");
    assert(attributes == 0 && borderCalls == 16 && titleCalls == 2);
}
"""


class PanelStyleTest(unittest.TestCase):
    def test_panel_styles_do_not_leak_to_the_following_write(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = src.index("void drawPanel(")
        end = src.index("\n}\n", start) + 2
        with TemporaryDirectory() as tmp:
            source = Path(tmp) / "panel.cpp"
            binary = source.with_suffix("")
            source.write_text(HARNESS.replace("@DRAW@", src[start:end]), encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", str(source), "-o", str(binary)],
                           check=True, timeout=30)
            subprocess.run([binary], cwd=tmp, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
