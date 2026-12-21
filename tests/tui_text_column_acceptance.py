"""Verify the exact TUI text writer's column limits without a real device."""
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
    assert(std::setlocale(LC_CTYPE, "C.UTF-8") ||
           std::setlocale(LC_CTYPE, "C.utf8"));
    auto check = [](int y, int x, int limit, const std::string& value,
                    const std::string& expected) {
        const int before = calls;
        drawText(y, x, value, limit);
        if (expected.empty()) {
            assert(calls == before);
        } else {
            assert(calls == before + 1);
            assert(row == y && col == x && captured == expected);
        }
    };
    check(3, 70, -1, u8"ą界Z", u8"ą");
    check(3, 70, -1, u8"界Z", u8"界");
    check(3, 68, 3, u8"ą界Z", u8"ą界");
    check(3, 71, -1, u8"界Z", "");
    check(3, 70, 1, u8"éZ", u8"é");
    check(3, 68, 4, u8"A\nąZ*", u8"A ąZ");
    check(3, 69, 0, u8"ą", "");
    // A clipped UTF-8 input can end in an incomplete code point. Do not write
    // raw fragments, even when the remaining column budget would allow them.
    check(3, 62, -1, std::string("\xc4"), "");
    check(3, 62, -1, std::string(u8"ąZ") + "\xe7\x95", u8"ąZ");
    check(3, 62, 3, std::string(u8"界") + "\xf0\x9f\x98", u8"界");
    check(-1, 0, -1, "X", "");
    check(25, 0, -1, "X", "");
    check(4, 72, -1, "X", "");
    check(4, -1, -1, "X", "");
    // The byte fallback in an ASCII locale must not persist when a UTF-8
    // terminal is active. Two bytes can contain a letter without its suffix.
    assert(std::setlocale(LC_CTYPE, "C"));
    check(5, 70, 2, u8"ąZ", u8"ą");
    check(5, 70, 2, "AZ*", "AZ");
    assert(std::setlocale(LC_CTYPE, "C.UTF-8") ||
           std::setlocale(LC_CTYPE, "C.utf8"));
    check(5, 70, 2, u8"ąZ", u8"ąZ");
}
"""


class TuiTextColumnAcceptance(unittest.TestCase):
    def test_text_fits_visible_columns_without_splitting_utf8(self):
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
