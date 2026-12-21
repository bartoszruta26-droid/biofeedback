"""Use a private curses terminal to check that F5 and F10 do not switch modules."""
import curses
import os
from pathlib import Path
import pty
import shutil
import subprocess
import sys
import tempfile
import time
import unittest

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = Path(__file__).resolve()
KEYS = ("KEY_UP", "KEY_DOWN", "KEY_HOME", "KEY_END", "KEY_ENTER")


def read_keys(window, receipt, count):
    window.keypad(True)
    window.timeout(1800)
    receipt.write_text("ready\n", encoding="ascii")
    keys = [window.getch() for _ in range(count)]
    receipt.write_text(" ".join(map(str, keys)), encoding="ascii")


@unittest.skipUnless(shutil.which("tput") and shutil.which("c++"), "needs terminfo and C++")
class FunctionKeysTest(unittest.TestCase):
    def test_function_keys_leave_selection_and_open_panel_unchanged(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        start = src.index("        switch (key) {\n        case KEY_UP:")
        end = src.index("        case KEY_LEFT:", start)
        default_at = src.index("        default:", end)
        default_end = src.index("\n        }", default_at)
        header = "\n".join(f"#define {key} {getattr(curses, key)}" for key in KEYS)
        code = '#include "tui/TuiModel.hpp"\n#include <iostream>\n' + header + """
int main() {
    std::size_t selected = 0, active = 0;
    int key;
    while (std::cin >> key) {
""" + src[start:end] + src[default_at:default_end] + """
        }
        std::cout << selected << ' ' << active << '\\n';
    }
}
"""
        with tempfile.TemporaryDirectory() as temp:
            work = Path(temp)
            cpp, binary = work / "keys.cpp", work / "keys"
            cpp.write_text(code, encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-I", ROOT / "include", cpp, ROOT / "src/tui/TuiModel.cpp",
                            "-o", binary], check=True, timeout=30)
            for term in ("xterm", "screen"):
                with self.subTest(term=term):
                    def term_key(name):
                        return subprocess.check_output(["tput", "-T", term, name], timeout=5)

                    payload = term_key("kcud1") + term_key("kf5") + term_key("kf10") + b"\r"
                    receipt = work / term
                    master, slave = pty.openpty()
                    try:
                        with subprocess.Popen([sys.executable, SCRIPT, "--reader", receipt],
                                              stdin=slave, stdout=slave, stderr=slave,
                                              env={**os.environ, "TERM": term}) as proc:
                            try:
                                deadline = time.monotonic() + 3
                                while not receipt.exists() or receipt.read_text(encoding="ascii") != "ready\n":
                                    self.assertIsNone(proc.poll(), "curses reader exited before ready")
                                    self.assertLess(time.monotonic(), deadline, "curses not ready")
                                    time.sleep(0.01)
                                self.assertEqual(os.write(master, payload), len(payload))
                                self.assertEqual(proc.wait(timeout=9), 0)
                            finally:
                                if proc.poll() is None:
                                    proc.kill()
                    finally:
                        os.close(master)
                        os.close(slave)
                    observed = receipt.read_text(encoding="ascii")
                    values = list(map(int, observed.split()))
                    self.assertEqual(values[:3], [curses.KEY_DOWN, curses.KEY_F5, curses.KEY_F10])
                    self.assertIn(values[3:], [[10], [13], [curses.KEY_ENTER]])
                    out = subprocess.check_output([binary], input=observed, text=True, timeout=5)
                    self.assertEqual(out.splitlines(), ["1 0", "1 0", "1 0", "1 1"])


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--reader":
        curses.wrapper(read_keys, Path(sys.argv[2]), 4)
    else:
        unittest.main()
