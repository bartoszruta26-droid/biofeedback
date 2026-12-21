"""Check visible TUI footer hints at the supported terminal boundary."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    root = Path(__file__).resolve().parents[1]
    source = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
    start = source.index("void draw(std::size_t selected,")
    end = source.index("\n}\n}", start) + 2
    text_start = source.index("std::size_t prefixBytesForColumns(")
    text_end = source.index("\nvoid drawPanel(", text_start)
    limits = "\n".join(line for line in source.splitlines()
                       if line.startswith(("constexpr int kMinimumRows", "constexpr int kMinimumColumns")))
    harness = limits + r'''
#include <algorithm>
#include <cassert>
#include <clocale>
#include <cwchar>
#include <string>
#include <vector>
#include "tui/TuiModel.hpp"
#include "tui/SingleLineText.hpp"

namespace sensor { struct SerialCommunication {}; }
struct LiveData {};
using QStringList = std::vector<std::string>;
constexpr int LINES=kMinimumRows;
int COLS=kMinimumColumns;
constexpr int A_BOLD=1, A_REVERSE=2;
int COLOR_PAIR(int) {return 0;}
void attron(int) {}
void attroff(int) {}
void erase() {}
void refresh() {}
void mvhline(int,int,char,int) {}
void drawPanel(int,int,int,int,const char*) {}

tui::Screen module;
std::string navigation, footer;
int draws=0;
void drawModule(tui::Screen screen, const sensor::SerialCommunication&,
                const std::vector<std::string>&, std::size_t, const LiveData&,
                const std::vector<std::string>&, const QStringList&, bool) {
    module=screen;
    ++draws;
}
void mvaddnstr(int y,int x,const char* text,int size) {
    if(x!=2) return;
    if(y==LINES-4) navigation.assign(text, size);
    if(y==LINES-3) footer.assign(text, size);
}
''' + source[text_start:text_end] + source[start:end] + r'''
int main() {
    assert(kMinimumColumns == 72 && kMinimumRows == 25);
    if (!std::setlocale(LC_CTYPE, "C")) return 1;
    const sensor::SerialCommunication emptySerial;
    const LiveData noData;
    const auto& screens=tui::TuiModel::screens();
    for(std::size_t active=0;active<screens.size();++active) {
        for(std::size_t selected=0;selected<screens.size();++selected) {
            for(int width : {kMinimumColumns, kMinimumColumns + 28}) {
                COLS=width;
                draws=0;
                navigation.clear();
                footer.clear();
                draw(selected,active,emptySerial,{},0,noData,{},{},false,{});
                assert(draws==1);
                assert(module==screens[active].id);
                assert(navigation==tui::TuiModel::navigationHint());
                assert(footer==tui::TuiModel::moduleHint(screens[active].id));
            }
        }
    }
}
'''
    with tempfile.TemporaryDirectory(prefix="biofeedback-tui-active-footer-") as folder:
        work = Path(folder)
        unit = work / "probe.cpp"
        executable = work / "probe"
        unit.write_text(harness, encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-I", str(root / "include"), str(unit),
                        str(root / "src/tui/TuiModel.cpp"), "-o", str(executable)],
                       cwd=work, check=True, timeout=30)
        subprocess.run([str(executable)], cwd=work, check=True, timeout=5)
    print("98 panel/selection/width combinations kept the complete visible keyboard hints.")


if __name__ == "__main__":
    main()
