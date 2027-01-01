"""Use terminal-decoded Tab and Space to verify neutral menu navigation."""
import curses
import os
from pathlib import Path
import pty
import select
import subprocess
import sys
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
DECODE = r"""
import curses, sys
def probe(window):
    window.keypad(True)
    window.timeout(1000)
    print("READY", file=sys.stderr, flush=True)
    return [window.getch() for _ in range(3)]
print("KEYS", *curses.wrapper(probe), file=sys.stderr, flush=True)
"""


class PlainTabSpaceMenuTests(unittest.TestCase):
    def decoded_keys(self, profile):
        subprocess.run(["infocmp", profile], check=True, stdout=subprocess.DEVNULL, timeout=5)
        master, slave = pty.openpty()
        try:
            with subprocess.Popen(
                [sys.executable, "-c", DECODE],
                stdin=slave, stdout=slave, stderr=subprocess.PIPE,
                env={**os.environ, "TERM": profile, "LC_ALL": "C"},
            ) as child:
                os.close(slave)
                slave = None
                ready, _, _ = select.select([child.stderr], [], [], 5)
                if not ready:
                    child.kill()
                self.assertTrue(ready, "test terminal did not initialize")
                line = child.stderr.readline()
                if line != b"READY\n":
                    child.kill()
                self.assertEqual(line, b"READY\n")
                os.write(master, b"\t \r")
                try:
                    _, report = child.communicate(timeout=5)
                except subprocess.TimeoutExpired:
                    child.kill()
                    child.communicate()
                    raise
                self.assertEqual(child.returncode, 0, report)
                label, *values = report.decode("ascii").split()
                self.assertEqual(label, "KEYS")
                self.assertEqual(len(values), 3)
                return [int(value) for value in values]
        finally:
            os.close(master)
            if slave is not None:
                os.close(slave)

    def test_tab_and_space_do_not_confirm_a_highlighted_module(self):
        src = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        begin = src.index("        switch (key) {\n        case KEY_UP:")
        end = src.index("        case KEY_LEFT:", begin)
        fallback = src.index("        default:", end)
        close = src.index("\n        }", fallback)
        for special in (r"'\t'", "9", "' '", "32"):
            self.assertNotIn(f"case {special}:", src[end:close])
        switch = src[begin:end] + src[fallback:close] + "\n}"
        keys = ("KEY_UP", "KEY_DOWN", "KEY_HOME", "KEY_END", "KEY_ENTER")
        defines = "".join(f"#define {key} {getattr(curses, key)}\n" for key in keys)
        with tempfile.TemporaryDirectory() as work:
            folder = Path(work)
            probe = folder / "menu.cpp"
            probe.write_text(
                '#include <iostream>\n#include "tui/TuiModel.hpp"\n' + defines
                + "int main() { std::size_t selected = 2, active = 1; int key;\n"
                + "while (std::cin >> key) {\n" + switch
                + "\nstd::cout << selected << ' ' << active << '\\n';\n}}\n",
                encoding="utf-8",
            )
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "include"),
                 str(probe), str(ROOT / "src/tui/TuiModel.cpp"), "-o", str(folder / "menu")],
                check=True, timeout=30,
            )
            for profile in ("xterm", "linux"):
                with self.subTest(profile=profile):
                    received = self.decoded_keys(profile)
                    self.assertEqual(received[:2], [9, 32])
                    self.assertIn(received[2], (curses.KEY_ENTER, 10, 13))
                    run = subprocess.run(
                        [str(folder / "menu")], input=" ".join(map(str, received)),
                        check=True, capture_output=True, text=True, timeout=5,
                    )
                    self.assertEqual(run.stdout.splitlines(), ["2 1", "2 1", "2 2"])


if __name__ == "__main__":
    unittest.main()
