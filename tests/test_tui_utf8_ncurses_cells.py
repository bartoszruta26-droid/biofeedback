"""Display synthetic Unicode labels with the real ncurses cell writer."""
import fcntl
import os
from pathlib import Path
import pty
import shutil
import struct
import subprocess
import tempfile
import termios
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include "tui/SingleLineText.hpp"
#include <algorithm>
#include <clocale>
#include <cwchar>
#include <curses.h>
#include <string>

@TEXT_WRITER@

static wchar_t cell(int row, int column) {
    wchar_t result[4]{};
    if (mvinnwstr(row, column, result, 1) == ERR) return L'\0';
    return result[0];
}

int main() {
    if (!std::setlocale(LC_CTYPE, "C.UTF-8") &&
        !std::setlocale(LC_CTYPE, "C.utf8")) return 5;
    if (initscr() == nullptr) return 6;
    if (resizeterm(25, 80) == ERR) {endwin(); return 7;}

    drawText(2, 10, u8"ąZ", 1);
    drawText(3, 10, u8"界Z", 1);
    drawText(4, 10, u8"界Z", 2);
    drawText(5, COLS - 1, u8"界Z");
    const bool pass = cell(2, 10) == L'ą' && cell(2, 11) == L' ' &&
                      cell(3, 10) == L' ' && cell(3, 11) == L' ' &&
                      cell(4, 10) == L'界' && cell(4, 12) == L' ' &&
                      cell(5, COLS - 1) == L' ' && cell(6, 0) == L' ';
    endwin();
    return pass ? 0 : 11;
}
"""


@unittest.skipUnless(os.name == "posix" and shutil.which("c++"), "POSIX C++ toolchain required")
class CursesTextCellsTests(unittest.TestCase):
    def test_utf8_labels_stop_at_the_last_whole_cell(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = src.index("std::size_t prefixBytesForColumns(")
        end = src.index("\nvoid drawPanel(", start)
        with tempfile.TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            output = source.with_suffix("")
            source.write_text(HARNESS.replace("@TEXT_WRITER@", src[start:end]), encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", "-I", str(ROOT / "include"), str(source),
                            "-o", str(output), "-lncursesw"], check=True, timeout=30)
            master, slave = pty.openpty()
            try:
                fcntl.ioctl(slave, termios.TIOCSWINSZ, struct.pack("HHHH", 25, 80, 0, 0))
                result = subprocess.run([str(output)], stdin=slave, stdout=slave,
                                        stderr=subprocess.PIPE, check=False, timeout=5,
                                        env={**os.environ, "TERM": "xterm", "LC_ALL": "C.UTF-8"})
            finally:
                os.close(slave)
                os.close(master)
            if result.returncode == 5:
                self.skipTest("C.UTF-8 locale unavailable")
            self.assertEqual(result.returncode, 0, result.stderr.decode(errors="replace"))


if __name__ == "__main__":
    unittest.main()
