"""Ensure the real TUI writer clips after normalizing rather than stopping at NUL."""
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
std::string captured;
int writes = 0;
int mvaddnstr(int y, int x, const char* input, int length) {
    assert(y == 4 && x == 68);
    captured.assign(input, length);
    ++writes;
    return 0;
}

@WRITER@

int main() {
    assert(std::setlocale(LC_CTYPE, "C.UTF-8") || std::setlocale(LC_CTYPE, "C.utf8"));
    const auto label = std::string("A\0", 2) + u8"界Ł";
    drawText(4, 68, label);
    assert(writes == 1 && captured == u8"A 界");
    drawText(4, 68, label, 3);
    assert(writes == 2 && captured == "A ");
    drawText(4, 68, label, 1);
    assert(writes == 3 && captured == "A");
    assert(label[1] == '\0');
}
"""


class TuiTextZeroByteTest(unittest.TestCase):
    def test_text_after_nul_is_rendered_if_the_whole_glyph_fits(self):
        main = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = main.index("std::size_t prefixBytesForColumns(")
        end = main.index("\nvoid drawPanel(", start)
        with TemporaryDirectory() as tmp:
            work = Path(tmp)
            cpp, binary = work / "probe.cpp", work / "probe"
            cpp.write_text(HARNESS.replace("@WRITER@", main[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "include"), cpp, "-o", binary],
                           cwd=work, check=True, timeout=20)
            subprocess.run([binary], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
