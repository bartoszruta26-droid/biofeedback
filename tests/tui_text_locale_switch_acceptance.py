"""Exercise the TUI text writer before and after selecting a UTF-8 locale."""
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

constexpr int LINES = 25, COLS = 72;
int calls = 0, row = -1, col = -1;
std::string captured;
int mvaddnstr(int y, int x, const char* text, int size) {
    ++calls;
    row = y;
    col = x;
    captured.assign(text, size);
    return 0;
}

@FUNCTIONS@

int main() {
    assert(std::setlocale(LC_CTYPE, "C"));
    drawText(2, 69, u8"ąAB", 3);
    assert(calls == 1 && captured == u8"ąA");
    drawText(3, 70, "A\tZ", 2);
    assert(calls == 2 && captured == "A ");
    assert(std::setlocale(LC_CTYPE, "C.UTF-8") ||
           std::setlocale(LC_CTYPE, "C.utf8"));
    drawText(2, 69, u8"ąAB", 3);
    assert(calls == 3 && captured == u8"ąAB");
    assert(std::setlocale(LC_CTYPE, "C"));
    drawText(2, 69, u8"ąAB", 3);
    assert(calls == 4 && captured == u8"ąA");
}
"""


class TuiTextLocaleAcceptance(unittest.TestCase):
    def test_c_locale_fallback_and_utf8_width_are_distinct(self):
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("\nvoid drawPanel(", start)
        with TemporaryDirectory() as work:
            source = Path(work) / "draw.cpp"
            output = source.with_suffix("")
            source.write_text(HARNESS.replace("@FUNCTIONS@", main[start:end]), encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "include"),
                 str(source), "-o", str(output)], check=True, timeout=30
            )
            subprocess.run([str(output)], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
