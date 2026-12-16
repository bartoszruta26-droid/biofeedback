"""Exercise the Diagnostic log's two filters together on fictional rows."""
import os
from pathlib import Path
import re
import subprocess
import tempfile
import unittest


class DiagnosticFilterIntersection(unittest.TestCase):
    def test_other_and_literal_text_are_both_required(self):
        source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(
            encoding="utf-8")
        start = source.index("bool DebugTab::matchesFilter(")
        matcher = source[start:source.index("\n}", start) + 2]
        categories = re.findall(r'm_filterCombo->addItem\(tr\("[^"]+"\), "([A-Z]+)"\);', source)
        self.assertEqual(categories[0], "ALL")
        self.assertIn("INFO", categories)
        self.assertIn("OTHER", categories)
        choices = ", ".join('"' + name + '"' for name in categories)
        fixture = r'''
#include <algorithm>
#include <cassert>
#include <cctype>
#include <string>
#include <vector>
namespace Qt { enum CaseSensitivity { CaseInsensitive }; }
#define QStringLiteral(s) QString(s)
struct QString : std::string {
    using std::string::string;
    bool isEmpty() const { return empty(); }
    bool contains(const QString& needle, Qt::CaseSensitivity) const {
        auto lower = [](unsigned char c){ return std::tolower(c); };
        std::string haystack = *this, query = needle;
        std::transform(haystack.begin(), haystack.end(), haystack.begin(), lower);
        std::transform(query.begin(), query.end(), query.begin(), lower);
        return haystack.find(query) != std::string::npos;
    }
    QString toString() const { return *this; }
};
struct Combo {
    QString selected = "OTHER";
    QString currentData() const { return selected; }
    int findData(const QString& key) const {
        const std::vector<QString> options = {CATEGORIES};
        const auto found = std::find(options.begin(), options.end(), key);
        return found == options.end() ? -1 : int(found - options.begin());
    }
};
struct LogEntry { QString message, type; };
struct DebugTab {
    QString m_messageFilter = "punkt";
    const Combo* m_filterCombo;
    bool matchesFilter(const LogEntry& entry) const;
};
'''.replace("CATEGORIES", choices) + matcher + r'''
int main() {
    Combo combo;
    const DebugTab tab{"punkt", &combo};
    assert(tab.matchesFilter({"PUNKT A", "FIKCYJNY"}));
    assert(tab.matchesFilter({"punkt B", "OTHER"}));
    assert(!tab.matchesFilter({"punkt C", "INFO"}));
    assert(!tab.matchesFilter({"przerwa", "FIKCYJNY"}));
    combo.selected = "ALL";
    assert(tab.matchesFilter({"punkt C", "INFO"}));
    assert(!tab.matchesFilter({"przerwa", "FIKCYJNY"}));
}
'''
        with tempfile.TemporaryDirectory() as work:
            unit = Path(work) / "fixture.cpp"
            binary = unit.with_suffix("")
            unit.write_text(fixture, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", str(unit), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([str(binary)], check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
