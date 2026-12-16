"""Check that highlighted TUI rows cannot change active panel hints."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    root = Path(__file__).resolve().parents[1]
    source = (root / "src/tui/main.cpp").read_text(encoding="utf-8")
    start = source.index("void draw(std::size_t selected,")
    end = source.index("\n}\n}", start) + 2
    harness = r'''
#include <cassert>
#include <string>
#include <vector>
#include "tui/TuiModel.hpp"

namespace sensor { struct SerialCommunication {}; }
struct LiveData {};
using QStringList = std::vector<std::string>;
constexpr int LINES=25, COLS=72, kMinimumRows=25, kMinimumColumns=72;
constexpr int A_BOLD=1, A_REVERSE=2;
int COLOR_PAIR(int) {return 0;}
void attron(int) {}
void attroff(int) {}
void erase() {}
void refresh() {}
void mvhline(int,int,char,int) {}
void drawPanel(int,int,int,int,const char*) {}

tui::Screen module;
std::string footer;
int draws=0;
void drawModule(tui::Screen screen, const sensor::SerialCommunication&,
                const std::vector<std::string>&, std::size_t, const LiveData&,
                const std::vector<std::string>&, const QStringList&, bool) {
    module=screen;
    ++draws;
}
void drawText(int y,int x,const std::string& text,int=0) {
    if(y==LINES-3 && x==2)footer=text;
}
''' + source[start:end] + r'''
int main() {
    const sensor::SerialCommunication emptySerial;
    const LiveData noData;
    const auto& screens=tui::TuiModel::screens();
    for(std::size_t active=0;active<screens.size();++active) {
        for(std::size_t selected=0;selected<screens.size();++selected) {
            draws=0;
            footer="not drawn";
            draw(selected,active,emptySerial,{},0,noData,{},{},false,{});
            assert(draws==1);
            assert(module==screens[active].id);
            assert(footer==tui::TuiModel::moduleHint(screens[active].id));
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
    print("Every selection/open-panel pair preserved the active module and its shortcut footer.")


if __name__ == "__main__":
    main()
