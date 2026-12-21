"""Exercise placeholder updates across empty and filtered diagnostic states."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <algorithm>
#include <cassert>
#include <deque>
#include <mutex>
#include <string>
#include <utility>

struct QString : std::string {
    using std::string::string;
    explicit QString(std::string value) : std::string(std::move(value)) {}
    QString arg(int value) const {
        auto text = std::string(*this);
        auto offset = text.find("%1");
        if (offset == std::string::npos) offset = text.find("%2");
        assert(offset != std::string::npos);
        text.replace(offset, 2, std::to_string(value));
        return QString(std::move(text));
    }
};
QString tr(const char* s) { return QString(s); }
int qBound(int lo, int value, int hi) { return std::clamp(value, lo, hi); }

struct Queue {
    std::deque<bool> rows{false, true, false};
    int size() const { return static_cast<int>(rows.size()); }
    bool isEmpty() const { return rows.empty(); }
    bool head() const { return rows.front(); }
    void dequeue() { rows.pop_front(); }
};
struct Label { QString text; void setText(QString value) { text = value; } };
struct Button { bool enabled = false; void setEnabled(bool next) { enabled = next; } };
struct Scroll { int maximum() const { return 100; } void setValue(int) { assert(false); } };
struct Terminal {
    Scroll scroll;
    QString hint;
    int hintWrites = 0;
    QString placeholderText() const { return hint; }
    void setPlaceholderText(QString text) { hint = text; ++hintWrites; }
    Scroll* verticalScrollBar() { return &scroll; }
};
struct DebugTab {
    Queue m_logEntries;
    std::mutex m_messageMutex;
    int m_maxLines = 10, m_visibleCount = 1, rebuilds = 0;
    bool m_autoScroll = false;
    Label label; Button clear, exportLog; Terminal terminal;
    Label* m_lblMessageCount = &label;
    Button* m_btnClear = &clear;
    Button* m_btnExport = &exportLog;
    Terminal* m_debugTerminal = &terminal;
    bool matchesFilter(bool value) const { return value; }
    void rebuildFilteredView() {
        ++rebuilds;
        m_visibleCount = std::count(m_logEntries.rows.begin(), m_logEntries.rows.end(), true);
        updateLogControls();
    }
    void updateLogControls();
    void setMaxLines(int);
};

@CODE@

int main() {
    DebugTab tab;
    tab.m_logEntries.rows.clear();
    tab.m_visibleCount = 0;
    for (int i = 0; i < 3; ++i) tab.updateLogControls();
    assert(tab.terminal.hint == "Brak wpisów diagnostycznych.");
    assert(tab.terminal.hintWrites == 1);
    assert(!tab.clear.enabled && !tab.exportLog.enabled);

    tab.m_logEntries.rows = {false};
    for (int i = 0; i < 3; ++i) tab.updateLogControls();
    assert(tab.terminal.hint == "Żaden wpis nie pasuje do filtrów.");
    assert(tab.terminal.hintWrites == 2);
    assert(tab.clear.enabled && !tab.exportLog.enabled);

    tab.m_logEntries.rows = {true};
    tab.m_visibleCount = 1;
    tab.updateLogControls();
    assert(tab.terminal.hintWrites == 2);
    assert(tab.clear.enabled && tab.exportLog.enabled);

    tab.m_logEntries.rows.clear();
    tab.m_visibleCount = 0;
    tab.updateLogControls();
    assert(tab.terminal.hint == "Brak wpisów diagnostycznych.");
    assert(tab.terminal.hintWrites == 3);
}
"""


class DiagnosticPlaceholderTest(unittest.TestCase):
    def test_idle_updates_do_not_reassign_the_diagnostic_placeholder(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = src.index("void DebugTab::updateLogControls()")
        end = src.index("\n}\n", start) + 2
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "placeholder.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@CODE@", src[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([binary], check=True, cwd=tmp, timeout=5)


if __name__ == "__main__":
    unittest.main()
