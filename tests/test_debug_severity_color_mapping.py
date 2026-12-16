#!/usr/bin/env python3
"""Compile the production diagnostic palette selector with fictional category labels."""
from pathlib import Path
from shutil import which
import re
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]


@unittest.skipUnless(which("c++"), "C++ compiler is needed for isolated palette test")
class DiagnosticSeverityPaletteTest(unittest.TestCase):
    def test_known_categories_keep_their_own_colors(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        function = re.search(
            r"^QColor DebugTab::getMessageColor\(const QString& type\) const\n\{.*?^\}",
            source, re.MULTILINE | re.DOTALL,
        )
        self.assertIsNotNone(function)
        harness = r"""
#include <cassert>
#include <string_view>
using QString = std::string_view;
struct QColor {
    int red, green, blue;
    bool operator==(const QColor&) const = default;
};
class DebugTab {
public:
    QColor getMessageColor(const QString&) const;
};
""" + function.group(0) + r"""
int main() {
    const DebugTab view;
    const auto neutral = view.getMessageColor("INFO");
    for (const auto other : {"", "fictitious", "ERROR_NOTE", "NOT_CRITICAL"}) {
        assert(view.getMessageColor(other) == neutral);
    }
    assert(view.getMessageColor("ERROR") == view.getMessageColor("CRITICAL"));
    const auto signalTypes = {"ERROR", "WARNING", "DATA", "SERIAL", "ARDUINO"};
    for (auto a = signalTypes.begin(); a != signalTypes.end(); ++a) {
        const auto color = view.getMessageColor(*a);
        assert(!(color == neutral));
        for (auto b = a + 1; b != signalTypes.end(); ++b) {
            assert(!(color == view.getMessageColor(*b)));
        }
    }
}
"""
        with tempfile.TemporaryDirectory(prefix="bio-diagnostic-palette-") as temporary:
            source_path = Path(temporary) / "test.cpp"
            binary = Path(temporary) / "test"
            source_path.write_text(harness, encoding="utf-8")
            build = subprocess.run(
                ["c++", "-std=c++20", "-Wall", "-Wextra", "-Werror",
                 str(source_path), "-o", str(binary)],
                check=False, capture_output=True, text=True, timeout=30,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            run = subprocess.run([binary], cwd=temporary, check=False,
                                 capture_output=True, text=True, timeout=5)
            self.assertEqual(run.returncode, 0, run.stderr)


if __name__ == "__main__":
    unittest.main()
