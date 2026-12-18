"""Check formatting and block boundaries for synthetic desktop diagnostics."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class DiagnosticAppendBlocks(unittest.TestCase):
    def test_first_entry_starts_at_first_line_and_later_entries_keep_order(self):
        src = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(
            encoding="utf-8")
        start = src.index("void DebugTab::appendVisibleEntry(QTextCursor&")
        function = src[start:src.index("\n}", start) + 2]
        fixture = r'''
#include <cassert>
#include <string>
#include <vector>

struct QStringLiteral {
    std::string format;
    explicit QStringLiteral(const char* s) : format(s) {}
    std::string arg(const std::string& a, const std::string& b,
                    const std::string& c) const {
        auto result = format;
        for (const auto& item : std::vector<std::pair<std::string, std::string>>{
                 {"%1", a}, {"%2", b}, {"%3", c}}) {
            auto at = result.find(item.first);
            assert(at != std::string::npos);
            result.replace(at, item.first.size(), item.second);
        }
        return result;
    }
};
struct LogEntry { std::string timestamp, type, message; };
struct QTextCharFormat { void setForeground(int) {} };
struct QTextCursor {
    std::vector<std::string> blocks{""};
    void insertBlock() { blocks.emplace_back(); }
    void insertText(const std::string& text, const QTextCharFormat&) { blocks.back() += text; }
};
struct DebugTab {
    int m_visibleCount = 0;
    int getMessageColor(const std::string&) const { return 0; }
    void appendVisibleEntry(QTextCursor&, const LogEntry&);
};
''' + function + r'''
int main() {
    DebugTab tab;
    QTextCursor cursor;
    tab.appendVisibleEntry(cursor, {"08:01:01", "INFO", "Próba A"});
    assert((cursor.blocks == std::vector<std::string>{"[08:01:01] [INFO] Próba A"}));
    assert(tab.m_visibleCount == 1);
    tab.appendVisibleEntry(cursor, {"08:01:02", "WARN", "Próba B"});
    assert((cursor.blocks == std::vector<std::string>{
        "[08:01:01] [INFO] Próba A", "[08:01:02] [WARN] Próba B"}));
    assert(tab.m_visibleCount == 2);
}
'''
        with tempfile.TemporaryDirectory() as directory:
            source = Path(directory) / "fixture.cpp"
            binary = Path(directory) / "fixture"
            source.write_text(fixture, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", str(source),
                            "-o", str(binary)], check=True, timeout=20)
            result = subprocess.run([str(binary)], cwd=directory,
                                    capture_output=True, text=True, timeout=5)
            self.assertEqual(result.returncode, 0, result.stderr)


if __name__ == "__main__":
    unittest.main()
