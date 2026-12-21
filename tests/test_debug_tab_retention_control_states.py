"""Exercise retention and the exact diagnostic counters on fictional entries."""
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
    void clear() { rows.clear(); }
};
struct Label { QString text; void setText(QString value) { text = value; } };
struct Button { bool enabled = false; void setEnabled(bool next) { enabled = next; } };
struct Scroll { int maximum() const { return 100; } void setValue(int) { assert(false); } };
struct Terminal {
    Scroll scroll;
    QString hint;
    QString placeholderText() const { return hint; }
    void setPlaceholderText(QString text) { hint = text; }
    Scroll* verticalScrollBar() { return &scroll; }
};
struct QThread { static int currentThread() { return 0; } };
namespace Qt { enum { QueuedConnection }; }
struct QMetaObject {
    template<class Callback> static void invokeMethod(void*, Callback, int) { assert(false); }
};
struct DebugTab {
    int thread() const { return 0; }
    std::mutex m_pendingMessageMutex;
    std::deque<int> m_pendingMessages;
    unsigned m_pendingMessageEpoch = 0;
    int m_messageCount = 0;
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
    void clearTerminal();
};

@CODE@

void baseline() {
    DebugTab tab;
    tab.setMaxLines(2);
    assert(tab.rebuilds == 0);
    assert(tab.label.text == "Widoczne: 1 / 2");
    assert(tab.clear.enabled && tab.exportLog.enabled);
    tab.setMaxLines(1);
    assert(tab.rebuilds == 1);
    assert(tab.label.text == "Widoczne: 0 / 1");
    assert(tab.clear.enabled && !tab.exportLog.enabled);
    assert(tab.terminal.hint == "Żaden wpis nie pasuje do filtrów.");
    tab.setMaxLines(8);
    assert(tab.rebuilds == 1);
    assert(tab.label.text == "Widoczne: 0 / 1");
}

void mixed_evictions_preserve_the_last_visible_entry() {
    DebugTab tab;
    tab.m_logEntries.rows = {true, false, false, true, false};
    tab.m_visibleCount = 2;
    tab.setMaxLines(2);
    assert((tab.m_logEntries.rows == std::deque<bool>{true, false}));
    assert(tab.rebuilds == 1);
    assert(tab.m_visibleCount == 1);
    assert(tab.label.text == "Widoczne: 1 / 2");
    assert(tab.clear.enabled && tab.exportLog.enabled);
}

void clear_turns_a_filtered_empty_view_into_an_empty_log() {
    DebugTab tab;
    tab.m_logEntries.rows = {false};
    tab.m_visibleCount = 0;
    tab.m_messageCount = 1;
    tab.updateLogControls();
    assert(tab.label.text == "Widoczne: 0 / 1");
    assert(tab.terminal.hint == "Żaden wpis nie pasuje do filtrów.");
    assert(tab.clear.enabled && !tab.exportLog.enabled);

    tab.clearTerminal();
    assert(tab.m_messageCount == 0);
    assert(tab.label.text == "Widoczne: 0 / 0");
    assert(tab.terminal.hint == "Brak wpisów diagnostycznych.");
    assert(!tab.clear.enabled && !tab.exportLog.enabled);

    tab.m_logEntries.rows.push_back(false);  // the existing filter still has no match
    tab.updateLogControls();
    assert(tab.label.text == "Widoczne: 0 / 1");
    assert(tab.terminal.hint == "Żaden wpis nie pasuje do filtrów.");
    assert(tab.clear.enabled && !tab.exportLog.enabled);
}

int main() {
    clear_turns_a_filtered_empty_view_into_an_empty_log();
    baseline();
    mixed_evictions_preserve_the_last_visible_entry();
}
"""


class DiagnosticRetentionControlTest(unittest.TestCase):
    def test_hidden_and_visible_evictions_keep_the_controls_consistent(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        def extract(signature):
            start = src.index(signature)
            end = src.index("\n}\n", start) + 2
            return src[start:end]
        fragment = extract("void DebugTab::updateLogControls()") + "\n" + extract(
            "void DebugTab::setMaxLines("
        ) + "\n" + extract("void DebugTab::clearTerminal()")
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "retention.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@CODE@", fragment), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([binary], check=True, cwd=tmp, timeout=5)


if __name__ == "__main__":
    unittest.main()
