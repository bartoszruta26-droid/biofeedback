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

struct QChar {
    char16_t value;
    QChar(char16_t ch) : value(ch) {}
    bool isHighSurrogate() const { return value >= 0xD800 && value <= 0xDBFF; }
    bool isLowSurrogate() const { return value >= 0xDC00 && value <= 0xDFFF; }
};
struct QString {
    std::u16string text;
    int size() const { return static_cast<int>(text.size()); }
    QChar at(int index) const { return text.at(index); }
    QString left(int size) const { return {text.substr(0, size)}; }
    void replace(QChar from, QChar to) { std::replace(text.begin(), text.end(), from.value, to.value); }
};

int main() {
@NORMALIZE@
    for (int limit : {@TYPE_LIMIT@, @MESSAGE_LIMIT@}) {
        const auto size = static_cast<std::size_t>(limit);
        auto short_text = std::u16string(size - 1, u'ą');
        assert(boundedLine({short_text}, limit).text == short_text);
        auto full = short_text + u"Ł";
        assert(boundedLine({full}, limit).text == full);
        assert(boundedLine({full + u"ogon"}, limit).text == full);
        auto pair_fits = std::u16string(size - 2, u'ą') + u"\U0001F7E2";
        assert(boundedLine({pair_fits + u"Z"}, limit).text == pair_fits);
        assert(boundedLine({short_text + u"\U0001F7E2"}, limit).text == short_text);
        auto final_separator = short_text + u"\u2028\nA";
        assert(boundedLine({final_separator}, limit).text == short_text + u" ");
    }
}
"""


class DiagnosticLineBoundsTest(unittest.TestCase):
    def test_synthetic_type_and_message_limits_preserve_the_boundary_character(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("        auto singleLine =")
        end = source.index("\n        LogEntry entry", start)
        self.assertIn("boundedLine(type, 64), boundedLine(message, 4096)", source[end:end + 230])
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
