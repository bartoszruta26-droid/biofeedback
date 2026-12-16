"""Exercise repeated diagnostics filtering against the actual C++ method."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string>
#include <utility>
#include <vector>
struct LogEntry { std::string type, text; };
struct Terminal {
    std::vector<std::string> rows;
    int clears = 0;
    void clear() { ++clears; rows.clear(); }
    Terminal* document() { return this; }
};
struct QTextCursor {
    enum { End };
    static int begun, ended;
    explicit QTextCursor(Terminal*) {}
    void movePosition(int where) { assert(where == End); }
    void beginEditBlock() { ++begun; }
    void endEditBlock() { ++ended; }
};
int QTextCursor::begun = 0;
int QTextCursor::ended = 0;
struct DebugTab {
    Terminal terminal;
    Terminal* m_debugTerminal = &terminal;
    std::vector<LogEntry> m_logEntries{{"INFO", "A"}, {"WARN", "B"}, {"INFO", "C"}};
    int m_visibleCount = 99;
    std::string filter;
    std::vector<int> controlCounts;
    bool matchesFilter(const LogEntry& entry) { return filter.empty() || entry.type == filter; }
    void appendVisibleEntry(QTextCursor&, const LogEntry& entry) {
        terminal.rows.push_back(entry.text);
        ++m_visibleCount;
    }
    void updateLogControls() { controlCounts.push_back(m_visibleCount); }
    void rebuildFilteredView();
};
"""
CHECK = r"""
int main() {
    DebugTab tab;
    const std::vector<std::pair<std::string, std::vector<std::string>>> cases{
        {"WARN", {"B"}}, {"OTHER", {}}, {"INFO", {"A", "C"}}, {"", {"A", "B", "C"}}
    };
    for (const auto& [filter, expected] : cases) {
        tab.filter = filter;
        tab.rebuildFilteredView();
        assert(tab.terminal.rows == expected);
        assert(tab.m_visibleCount == static_cast<int>(expected.size()));
        assert(tab.m_logEntries.size() == 3);
    }
    assert((tab.controlCounts == std::vector<int>{1,0,2,3}));
    assert(tab.terminal.clears == 4);
    assert(QTextCursor::begun == 4 && QTextCursor::ended == 4);
}
"""


@unittest.skipUnless(shutil.which("c++"), "C++ compiler required")
class RebuildDiagnosticsViewTests(unittest.TestCase):
    def test_repeated_filter_changes_rebuild_from_the_whole_cached_log(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("void DebugTab::rebuildFilteredView()")
        end = source.index("\nvoid DebugTab::addDebugMessage(", start)
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            cpp = root / "check.cpp"
            binary = root / "check"
            cpp.write_text(HARNESS + source[start:end] + CHECK, encoding="utf-8")
            built = subprocess.run(["c++", "-std=c++17", cpp, "-o", binary],
                                   cwd=root, capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            run = subprocess.run([binary], cwd=root, capture_output=True, text=True, timeout=10)
            self.assertEqual(run.returncode, 0, run.stderr)


if __name__ == "__main__":
    unittest.main()
