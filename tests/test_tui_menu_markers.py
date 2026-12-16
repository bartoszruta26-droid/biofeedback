"""Check text and emphasis of selected versus open TUI menu rows."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string>
#include <vector>
namespace sensor { struct SerialCommunication {}; }
struct LiveData {};
using QStringList = std::vector<std::string>;
namespace tui {
struct Item { int id; const char* title; };
struct TuiModel {
    static const std::vector<Item>& screens() {
        static const std::vector<Item> items{{0,"One"},{1,"Two"},{2,"Three"},{3,"Four"},
                                             {4,"Five"},{5,"Six"},{6,"Seven"}};
        return items;
    }
    static const char* navigationHint() { return ""; }
    static const char* moduleHint(int) { return ""; }
};
}
constexpr int LINES=25, COLS=72, kMinimumRows=25, kMinimumColumns=72;
constexpr int A_BOLD=1, A_REVERSE=2;
int COLOR_PAIR(int) { return 0; }
int attributes = 0;
struct Cell { int y, x, width, style; std::string text; };
std::vector<Cell> menu;
void attron(int mask) { attributes |= mask; }
void attroff(int mask) { attributes &= ~mask; }
void erase() { menu.clear(); }
void refresh() {}
void mvhline(int,int,char,int) {}
void drawPanel(int,int,int,int,const char*) {}
void drawModule(int, const sensor::SerialCommunication&,
                const std::vector<std::string>&, std::size_t, const LiveData&,
                const std::vector<std::string>&, const QStringList&, bool) {}
void drawText(int y,int x,const std::string& text,int width=-1) {
    if (x == 3) menu.push_back({y,x,width,attributes,text});
}
"""
CHECK = r"""
int main() {
    const auto& items = tui::TuiModel::screens();
    for(std::size_t open=0;open<items.size();++open) {
        for(std::size_t selected=0;selected<items.size();++selected) {
            draw(selected,open,{}, {},0,{}, {},{},false,{});
            assert(menu.size() == items.size());
            for(std::size_t i=0;i<items.size();++i) {
                const auto& row=menu[i];
                assert(row.y==5+static_cast<int>(i) && row.x==3 && row.width==18);
                assert(row.text.substr(4)==items[i].title);
                assert(row.text[0]==(i==selected?'>':' '));
                assert(row.text[2]==(i==open?'*':' '));
                assert(row.text[1]==' ' && row.text[3]==' ');
                assert(row.style==(i==selected?(A_REVERSE|A_BOLD):0));
            }
            assert(attributes==0);
        }
    }
}
"""


@unittest.skipUnless(shutil.which("c++"), "requires C++ compiler")
class TuiMenuIndicatorTests(unittest.TestCase):
    def test_selection_and_open_markers_are_stable_without_color(self):
        source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = source.index("void draw(std::size_t selected,")
        end = source.index("\n}\n}", start) + 2
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            unit, binary = root / "probe.cpp", root / "probe"
            unit.write_text(HARNESS + source[start:end] + CHECK, encoding="utf-8")
            built = subprocess.run(["c++", "-std=c++17", unit, "-o", binary], cwd=root,
                                   capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            seen = subprocess.run([binary], cwd=root, capture_output=True, text=True, timeout=10)
            self.assertEqual(seen.returncode, 0, seen.stderr)


if __name__ == "__main__":
    unittest.main()
