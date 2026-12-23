"""Check the restricted TUI notice without opening a session or running exit code."""
import os
from pathlib import Path
import re
import subprocess
import tempfile


def main():
    source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(encoding="utf-8")
    limits = re.findall(r"constexpr int kMinimum(?:Rows|Columns) = \d+;", source)
    assert len(limits) == 2
    matches = re.findall(
        r'(if \(LINES < kMinimumRows \|\| COLS < kMinimumColumns\) \{\n'
        r'(?=[ \t]*drawText\(0, 0,)[^}]+})', source)
    assert len(matches) == 1
    code = "\n".join(limits) + r'''
#include <cassert>
#include <string>
#include <vector>

int LINES, COLS, refreshes;
std::vector<std::string> lines;
bool normal;
void drawText(int row, int col, const char* text) {
    assert(row == static_cast<int>(lines.size()) && col == 0);
    lines.emplace_back(text);
}
void refresh() { ++refreshes; }
void notice(const std::string& exitWarning) {
    DRAW_SCOPE
    normal = true;
}

void check(int rows, int columns, bool pending) {
    LINES = rows; COLS = columns;
    normal = false; refreshes = 0; lines.clear();
    notice(pending ? "synthetic detailed exit action X" : "");
    const bool narrow = rows < kMinimumRows || columns < kMinimumColumns;
    if (!narrow) {
        assert(normal && refreshes == 0 && lines.empty());
        return;
    }
    assert(!normal && refreshes == 1 && lines.size() == (pending ? 3u : 2u));
    assert(lines[0].find("72 x 25") != std::string::npos);
    assert(lines[1].find("Q/Esc") != std::string::npos);
    if (pending) assert(lines[2] == "Dane oczekuja. Powieksz terminal.");
    for (const auto& line : lines) {
        assert(line.find("synthetic detailed") == std::string::npos);
    }
}
int main() {
    for (bool pending : {false,true}) {
        check(kMinimumRows, kMinimumColumns, pending);
        check(kMinimumRows - 1, kMinimumColumns, pending);
        check(kMinimumRows, kMinimumColumns - 1, pending);
    }
}
'''.replace("DRAW_SCOPE", matches[0])
    with tempfile.TemporaryDirectory(prefix="tui-narrow-notice-") as directory:
        folder = Path(directory)
        cpp, exe = folder / "test.cpp", folder / "test"
        cpp.write_text(code, encoding="utf-8")
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
             "-Werror", "-UNDEBUG", str(cpp), "-o", str(exe)], check=True, timeout=30
        )
        subprocess.run([str(exe)], check=True, timeout=5)
    print("6 size/notice cases passed with synthetic screen calls")


if __name__ == "__main__":
    main()
