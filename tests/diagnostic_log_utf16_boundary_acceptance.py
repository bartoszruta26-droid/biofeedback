"""Isolated test of the log-view truncation lambda with synthetic UTF-16."""
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]


class DiagnosticLogBoundaryTests(unittest.TestCase):
    def test_limit_does_not_split_supplementary_character(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = src.index("auto singleLine = ", src.index("void DebugTab::addDebugMessage"))
        end = src.index("\n        };", start) + len("\n        };")
        program = r"""
#include <cassert>
#include <string>

class QChar {
    char16_t c;
public:
    explicit QChar(int value) : c(static_cast<char16_t>(value)) {}
    bool isHighSurrogate() const { return c >= 0xd800 && c <= 0xdbff; }
    bool isLowSurrogate() const { return c >= 0xdc00 && c <= 0xdfff; }
    operator char16_t() const { return c; }
};

class QString {
    std::u16string text;
public:
    explicit QString(const std::u16string& s) : text(s) {}
    int size() const { return static_cast<int>(text.size()); }
    QChar at(int index) const { return QChar(text.at(index)); }
    QString left(int count) const { return QString(text.substr(0, count)); }
    void replace(QChar old, QChar replacement) {
        for (auto& c : text) if (c == old) c = replacement;
    }
    const std::u16string& units() const { return text; }
};

int main() {
""" + src[start:end] + r"""
    const std::u16string pair = u"\U0001f6b2";
    for (int limit : {64, 4096}) {
        for (int tail : {0, 1, 2}) {
            const std::u16string prefix(limit - tail, u'A');
            const std::u16string expected = tail == 2 ? prefix + pair : prefix;
            assert(singleLine(QString(prefix + pair + u"Z"), limit).units() == expected);
        }
    }
    assert(singleLine(QString(pair), 0).units().empty());
    assert(singleLine(QString(pair), 2).units() == pair);
    assert(singleLine(QString(u"A\rB\nC\u2028D\u2029E"), 64).units() == u"A B C D E");
}
"""
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            unit = root / "log.cpp"
            binary = root / "log"
            unit.write_text(program, encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(unit), "-o", str(binary)], check=True)
            result = subprocess.run([str(binary)], cwd=root, capture_output=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr.decode())


if __name__ == "__main__":
    unittest.main()
