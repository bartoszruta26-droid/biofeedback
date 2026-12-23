"""Check the restricted TUI notice without opening a session or running exit code."""
import fcntl
import os
import pty
from pathlib import Path
import re
import struct
import subprocess
import tempfile
import termios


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
#include <sys/ioctl.h>
#include <unistd.h>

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
int main(int argc, char** argv) {
    assert(argc == 3 && isatty(STDIN_FILENO));
    winsize current{};
    assert(ioctl(STDIN_FILENO, TIOCGWINSZ, &current) == 0);
    assert(current.ws_row == std::stoi(argv[1]));
    assert(current.ws_col == std::stoi(argv[2]));
    for (bool pending : {false,true})
        check(current.ws_row, current.ws_col, pending);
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
        dimensions = {name: int(value) for name, value in
                      re.findall(r"kMinimum(Rows|Columns) = (\d+);", source)}
        rows, columns = dimensions["Rows"], dimensions["Columns"]
        master, slave = pty.openpty()
        try:
            for height, width in ((rows, columns), (rows - 1, columns),
                                  (rows, columns - 1), (rows, columns)):
                fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", height, width, 0, 0))
                subprocess.run([str(exe), str(height), str(width)], stdin=slave, check=True, timeout=5)
        finally:
            os.close(slave)
            os.close(master)
    print("8 notice cases using kernel PTY dimensions and synthetic screen calls")


if __name__ == "__main__":
    main()
