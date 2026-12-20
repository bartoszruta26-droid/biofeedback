"""Check that the diagnostic text filter searches the message, not its displayed prefix."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string>

namespace Qt { enum CaseSensitivity { CaseInsensitive }; }

struct QString : std::string {
    using std::string::string;
    bool isEmpty() const { return empty(); }
    const QString& toString() const { return *this; }
    bool contains(const QString& text, Qt::CaseSensitivity) const {
        auto asciiLower = [](std::string value) {
            for (char& ch : value)
                if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
            return value;
        };
        return asciiLower(*this).find(asciiLower(text)) != npos;
    }
};
#define QStringLiteral(text) QString(text)
struct LogEntry { QString time, type, message; };
struct Filter {
    QString currentData() const { return "ALL"; }
    int findData(const QString&) const { assert(false); return -1; }
};
struct DebugTab {
    QString m_messageFilter;
    Filter filter;
    Filter* m_filterCombo = &filter;
    bool matchesFilter(const LogEntry&) const;
};

@FILTER@

int main(int argc, char**) {
    DebugTab view;
    const LogEntry prefixOnly{"12:34:56.789", "INFO", "Fikcyjny wpis"};
    const LogEntry messageOnly{"08:00:00.000", "DEBUG", "Cytat [Info] z 12:34:56.789"};
    view.m_messageFilter = argc == 1 ? "[info]" : "12:34:56.789";
    assert(!view.matchesFilter(prefixOnly));
    assert(view.matchesFilter(messageOnly));
    view.m_messageFilter = "";
    assert(view.matchesFilter(prefixOnly));
    assert(view.matchesFilter(messageOnly));
}
"""


class DiagnosticTextFilterPrefixTest(unittest.TestCase):
    def test_literal_category_and_timestamp_in_the_message_are_searchable(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("bool DebugTab::matchesFilter(")
        end = source.index("\n}\n", start) + 2
        with TemporaryDirectory() as work:
            folder = Path(work)
            cpp = folder / "filter.cpp"
            output = folder / "filter"
            cpp.write_text(HARNESS.replace("@FILTER@", source[start:end]), encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(output)],
                cwd=folder, check=True, timeout=30
            )
            for args in ([], ["timestamp"]):
                with self.subTest(args=args):
                    subprocess.run([output, *args], cwd=folder, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
