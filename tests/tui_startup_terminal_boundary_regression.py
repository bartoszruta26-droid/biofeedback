#!/usr/bin/env python3
"""Check initial TUI geometry without starting the app, ncurses, or any device."""
from pathlib import Path
from shutil import which
import re
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(which("c++"), "C++ compiler is needed for the startup guard test")
class StartupTerminalBoundaryTest(unittest.TestCase):
    def test_startup_restores_terminal_only_below_the_minimum(self):
        source = (ROOT / "src/tui/main.cpp").read_text(encoding="utf-8")
        declarations = re.findall(r"^constexpr int kMinimum(?:Rows|Columns) = \d+;", source, re.M)
        self.assertEqual(len(declarations), 2)
        match = re.search(
            r"    timeout\(250\);\s*(    if \(LINES[^\n]+\{.*?\n    \})",
            source, re.S,
        )
        self.assertIsNotNone(match)
        harness = r"""
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <utility>
#include <vector>
""" + "\n".join(declarations) + r"""
static int LINES, COLS;
static std::vector<int> actions;
int endwin() { actions.push_back(1); return 0; }
struct FakeMeasurementEngine {
    void unsubscribe(int token) { assert(token == 19); actions.push_back(2); }
};
int start(int rows, int cols) {
    LINES = rows;
    COLS = cols;
    FakeMeasurementEngine engine;
    auto* measurementEngine = &engine;
    const int measurementToken = 19;
""" + match.group(1) + r"""
    return EXIT_SUCCESS;
}
int main() {
    for (const auto& size : {std::pair{24,72}, std::pair{25,71}, std::pair{24,71}}) {
        actions.clear();
        assert(start(size.first, size.second) == EXIT_FAILURE);
        assert((actions == std::vector<int>{1,2}));
    }
    for (const auto& size : {std::pair{25,72}, std::pair{26,73}}) {
        actions.clear();
        assert(start(size.first, size.second) == EXIT_SUCCESS);
        assert(actions.empty());
    }
}
"""
        with tempfile.TemporaryDirectory(prefix="tui-start-boundary-") as directory:
            source_path = Path(directory) / "probe.cpp"
            binary = Path(directory) / "probe"
            source_path.write_text(harness, encoding="utf-8")
            build = subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(source_path), "-o", str(binary)],
                capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([binary], cwd=directory, capture_output=True, text=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertEqual(result.stderr.splitlines(), ["Terminal must be at least 72x25 characters."] * 3)


if __name__ == "__main__":
    unittest.main()
