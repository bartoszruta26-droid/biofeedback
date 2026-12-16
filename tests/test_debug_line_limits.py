"""Check diagnostic text bounds with fictional strings, without opening Qt."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <algorithm>
#include <cassert>
#include <string>

using QChar = char16_t;
struct QString {
    std::u16string text;
    QString left(int size) const { return {text.substr(0, size)}; }
    void replace(QChar from, QChar to) { std::replace(text.begin(), text.end(), from, to); }
};

int main() {
@NORMALIZE@
    for (int limit : {@TYPE_LIMIT@, @MESSAGE_LIMIT@}) {
        const auto size = static_cast<std::size_t>(limit);
        auto short_text = std::u16string(size - 1, u'ą');
        assert(singleLine({short_text}, limit).text == short_text);
        auto full = short_text + u"Ł";
        assert(singleLine({full}, limit).text == full);
        assert(singleLine({full + u"ogon"}, limit).text == full);
        auto final_separator = short_text + u"\u2028\nA";
        assert(singleLine({final_separator}, limit).text == short_text + u" ");
    }
}
"""


class DiagnosticLineBoundsTest(unittest.TestCase):
    def test_synthetic_type_and_message_limits_preserve_the_boundary_character(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("        auto singleLine =")
        end = source.index("\n        LogEntry entry", start)
        self.assertIn("singleLine(type, 64), singleLine(message, 4096)", source[end:end + 230])
        with TemporaryDirectory() as directory:
            work = Path(directory)
            probe, binary = work / "probe.cpp", work / "probe"
            probe.write_text(HARNESS.replace("@NORMALIZE@", source[start:end])
                             .replace("@TYPE_LIMIT@", "64").replace("@MESSAGE_LIMIT@", "4096"),
                             encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            probe, "-o", binary], cwd=work, check=True, timeout=20)
            subprocess.run([binary], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
