#!/usr/bin/env python3
"""Exercise the actual footer fragment with a small terminal-row model."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
module = source.index("    drawModule(screens[active].id")
start = source.index("    attron(COLOR_PAIR(1));", module)
end = source.index("    if (!exitWarning.empty())", start)
footer = source[start:end]

harness = r"""
#include <algorithm>
#include <array>
#include <cassert>
#include <string>
#include "tui/TuiModel.hpp"
constexpr int LINES = 25, COLS = 72;
std::array<std::string, LINES> rows;

int COLOR_PAIR(int) { return 0; }
void attron(int) {}
void attroff(int) {}
void mvhline(int y, int x, char c, int width) {
    rows.at(y).replace(x, width, width, c);
}
void drawText(int y, int x, const std::string& value) {
    rows.at(y).replace(x, value.size(), value);
}

void render(std::size_t active) {
    const auto& screens = tui::TuiModel::screens();
@@FOOTER@@
}

std::string line(const char* label) {
    std::string out(COLS, ' ');
    out.replace(2, std::string(label).size(), label);
    return out;
}

int main() {
    rows.fill(std::string(COLS, '!'));
    using S = tui::Screen;
    for (auto screen : {S::Training, S::Settings, S::Patients, S::Diagnostics,
                        S::Devices, S::Dashboard}) {
        render(static_cast<std::size_t>(screen));
        assert(rows[LINES-4] == line(tui::TuiModel::navigationHint()));
        assert(rows[LINES-3] == line(tui::TuiModel::moduleHint(screen)));
        assert(rows[LINES-2] == std::string(COLS, '!'));
    }
}
"""

with TemporaryDirectory(prefix="biofeedback-tui-footer-") as directory:
    work = Path(directory)
    unit = work / "footer.cpp"
    unit.write_text(harness.replace("@@FOOTER@@", footer), encoding="utf-8")
    exe = work / "footer"
    subprocess.run(["c++", "-std=c++17", "-I", str(ROOT / "include"), str(unit),
                    str(ROOT / "src/tui/TuiModel.cpp"), "-o", str(exe)], check=True)
    subprocess.run([str(exe)], cwd=work, check=True, timeout=5)

print("TUI footer: six module transitions clear unused shortcut rows")
