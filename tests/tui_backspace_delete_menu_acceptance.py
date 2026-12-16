"""Exercise the menu switch with decoded ncurses Backspace and Delete keys."""
import curses
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <iostream>
#include "tui/TuiModel.hpp"
@KEYS@
int main() {
    std::size_t selected=0, active=0;
    for (const int key : {KEY_DOWN,KEY_ENTER,KEY_DOWN,KEY_BACKSPACE,KEY_DC,KEY_DOWN}) {
@SWITCH@
        std::cout << selected << ' ' << active << '\n';
    }
}
"""


class BackspaceDeleteMenuTest(unittest.TestCase):
    def test_delete_keys_leave_selection_and_open_module_distinct(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        begin = src.index("        switch (key) {\n        case KEY_UP:")
        end = src.index("        case KEY_LEFT:", begin)
        fallback = src.index("        default:", end)
        close = src.index("\n        }", fallback)
        for key in ("KEY_BACKSPACE", "KEY_DC"):
            self.assertNotIn(f"case {key}:", src[begin:close])
        switch = src[begin:end] + src[fallback:close] + "\n}"
        keys = ("KEY_UP","KEY_DOWN","KEY_HOME","KEY_END","KEY_ENTER","KEY_BACKSPACE","KEY_DC")
        defines = "".join(f"#define {key} {getattr(curses, key)}\n" for key in keys)
        with TemporaryDirectory() as work:
            src = Path(work) / "menu.cpp"
            binary = src.with_suffix("")
            src.write_text(HARNESS.replace("@KEYS@", defines).replace("@SWITCH@", switch),
                           encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-I", str(ROOT / "include"),
                            str(src), str(ROOT / "src/tui/TuiModel.cpp"), "-o", str(binary)],
                           check=True, timeout=30)
            probe = subprocess.run([binary], check=True, text=True, capture_output=True, timeout=5)
            self.assertEqual(probe.stdout.splitlines(), ["1 0", "1 1", "2 1", "2 1", "2 1", "3 1"])


if __name__ == "__main__":
    unittest.main()
