"""Test the viewport gate before key dispatch, without running any actions."""
import curses
import os
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
minimum = "\n".join(
    re.search(rf"^constexpr int {name} = \d+;", SOURCE, re.MULTILINE).group()
    for name in ("kMinimumRows", "kMinimumColumns")
)
read_key = SOURCE.index("        int key = getch();")
start = SOURCE.index("        if (LINES < kMinimumRows", read_key)
end = SOURCE.index("\n        if (key != ERR", start)
guard = SOURCE[start:end]

fixture = r'''
#include <initializer_list>
#include <iostream>
#include <utility>
''' + minimum + "\n" + "\n".join(
    f"constexpr int {name} = {getattr(curses, name)};"
    for name in ("ERR", "KEY_RESIZE", "KEY_UP", "KEY_END", "KEY_ENTER")
) + r'''
std::pair<int, bool> classify(int key, int rows, int columns, bool discardArmed) {
    const int LINES = rows, COLS = columns;
''' + guard + r'''
    return {key, discardArmed};
}
int main() {
    const int keys[] = {ERR, KEY_RESIZE, KEY_UP, KEY_END, KEY_ENTER, 10,
                        'x', 'X', 'q', 'Q', 27, 'z'};
    int cases = 0;
    for (int rows : {kMinimumRows - 1, kMinimumRows})
        for (int cols : {kMinimumColumns - 1, kMinimumColumns})
            for (bool armed : {false, true})
                for (int key : keys) {
                    const bool wide = rows >= kMinimumRows && cols >= kMinimumColumns;
                    const bool exitKey = key == 'q' || key == 'Q' || key == 27;
                    const int expected = wide || exitKey ? key : ERR;
                    if (classify(key, rows, cols, armed) != std::make_pair(expected, wide && armed))
                        return 1;
                    ++cases;
                }
    std::cout << cases << " isolated viewport/key classifications passed\n";
}
'''
with tempfile.TemporaryDirectory(prefix="biofeedback-tui-key-gate-") as work:
    folder = Path(work)
    code, binary = folder / "gate.cpp", folder / "gate"
    code.write_text(fixture, encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                    str(code), "-o", str(binary)], check=True, timeout=60)
    subprocess.run([str(binary)], check=True, timeout=15)
