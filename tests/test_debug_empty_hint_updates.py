"""Check when the diagnostic empty hint changes, using actual source and fake controls."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <deque>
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
    int m_visibleCount = 0;
    bool m_autoScroll = false;
    Label label; Button clear, exportLog; Terminal terminal;
    Label* m_lblMessageCount = &label;
    Button* m_btnClear = &clear;
    Button* m_btnExport = &exportLog;
    Terminal* m_debugTerminal = &terminal;
    void updateLogControls();
};

@CODE@

int main() {
    DebugTab tab;
    tab.m_logEntries.rows.clear();
    auto refresh = [&](int visible, int writes, const std::string& hint) {
        tab.m_visibleCount = visible;
        for (int i = 0; i < 4; ++i) tab.updateLogControls();
        assert(tab.terminal.hintWrites == writes);
        assert(tab.terminal.hint == hint);
    };
    refresh(0, 1, "Brak wpisów diagnostycznych.");
    tab.m_logEntries.rows = {false};
    refresh(0, 2, "Żaden wpis nie pasuje do filtrów.");
    tab.m_logEntries.rows = {true};
    refresh(1, 2, "Żaden wpis nie pasuje do filtrów.");
    tab.m_logEntries.rows = {false, false};
    refresh(0, 2, "Żaden wpis nie pasuje do filtrów.");
    tab.m_logEntries.rows.clear();
    refresh(0, 3, "Brak wpisów diagnostycznych.");
}
"""


class DiagnosticEmptyHintUpdatesTest(unittest.TestCase):
    def test_empty_hint_is_updated_once_per_real_transition(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = src.index("void DebugTab::updateLogControls()")
        end = src.index("\n}\n", start) + 2
        with TemporaryDirectory() as work:
            folder = Path(work)
            cpp = folder / "hint.cpp"
            output = folder / "hint"
            cpp.write_text(HARNESS.replace("@CODE@", src[start:end]), encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(output)],
                cwd=folder, check=True, timeout=30
            )
            subprocess.run([output], cwd=folder, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
