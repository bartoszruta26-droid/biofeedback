"""Check TUI panel bounds with the real drawing logic and recorded calls."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest


ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <array>
#include <cassert>
#include <string>
#include <vector>

constexpr int LINES=25, COLS=72, A_BOLD=16;
constexpr int ACS_HLINE=1, ACS_VLINE=2, ACS_ULCORNER=3, ACS_URCORNER=4,
              ACS_LLCORNER=5, ACS_LRCORNER=6;
int COLOR_PAIR(int n) { return n; }
void attron(int) {}
void attroff(int) {}
std::vector<std::array<int,4>> lines;
std::vector<std::array<int,3>> corners, titles;
std::string title_text;
int mvhline(int y,int x,int c,int n) { lines.push_back({y,x,c,n}); return 0; }
int mvvline(int y,int x,int c,int n) { lines.push_back({y,x,c,n}); return 0; }
int mvaddch(int y,int x,int c) { corners.push_back({y,x,c}); return 0; }
void drawText(int y,int x,const char* title,int width) {
    titles.push_back({y,x,width});
    title_text=title;
}
@PANEL@

void check(int y,int x,int height,int width) {
    lines.clear(); corners.clear(); titles.clear();
    drawPanel(y,x,height,width,"Fikcyjny panel");
    const int bottom=y+height-1, right=x+width-1;
    const std::vector<std::array<int,4>> expectedLines={
        {y,x,ACS_HLINE,width},{bottom,x,ACS_HLINE,width},
        {y,x,ACS_VLINE,height},{y,right,ACS_VLINE,height}};
    const std::vector<std::array<int,3>> expectedCorners={
        {y,x,ACS_ULCORNER},{y,right,ACS_URCORNER},
        {bottom,x,ACS_LLCORNER},{bottom,right,ACS_LRCORNER}};
    const std::vector<std::array<int,3>> expectedTitles={{y,x+2,width-4}};
    assert(lines==expectedLines && corners==expectedCorners && titles==expectedTitles);
    assert(title_text=="Fikcyjny panel");
}
int main() {
    check(0,0,25,72);
    check(22,68,3,4);
    check(4,4,8,18);
    lines.clear(); corners.clear(); titles.clear();
    for(const std::array<int,4>& panel : {std::array<int,4>{0,0,2,4}, {0,0,3,3},
         {-1,0,3,4}, {0,-1,3,4}, {23,68,3,4}, {22,69,3,4}}) {
        drawPanel(panel[0],panel[1],panel[2],panel[3],"Poza zakresem");
        assert(lines.empty() && corners.empty() && titles.empty());
    }
}
"""


class TuiPanelBoundaryTest(unittest.TestCase):
    def test_only_panels_inside_terminal_draw_borders_and_title(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = src.index("void drawPanel(")
        end = src.index("\n}\n", start) + len("\n}")
        with TemporaryDirectory() as temp:
            path = Path(temp) / "panel.cpp"
            exe = path.with_suffix("")
            path.write_text(HARNESS.replace("@PANEL@", src[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(exe)], timeout=30, check=True)
            subprocess.run([str(exe)], cwd=temp, timeout=5, check=True)


if __name__ == "__main__":
    unittest.main()
