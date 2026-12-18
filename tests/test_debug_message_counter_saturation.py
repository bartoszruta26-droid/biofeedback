"""Exercise diagnostic count saturation and clear with a synthetic queue."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <algorithm>
#include <cassert>
#include <deque>
#include <limits>
#include <mutex>
#include <string>
#include <cstdint>

using quint64 = std::uint64_t;
struct QChar {
    char16_t value;
    QChar(char16_t ch) : value(ch) {}
    bool isHighSurrogate() const { return value >= 0xD800 && value <= 0xDBFF; }
    bool isLowSurrogate() const { return value >= 0xDC00 && value <= 0xDFFF; }
};
struct QString {
    std::u16string value;
    int size() const { return static_cast<int>(value.size()); }
    QChar at(int index) const { return value.at(index); }
    QString left(int n) const { return {value.substr(0, n)}; }
    void replace(QChar from, QChar to) { std::replace(value.begin(), value.end(), from.value, to.value); }
};
struct QDateTime {
    static QDateTime currentDateTime() { return {}; }
    QString toString(const char*) const { return {u"12:00:00.000"}; }
};
struct QThread { static int currentThread() { return 0; } };
namespace Qt { enum Connection { QueuedConnection }; }
struct QMetaObject {
    template<class F> static void invokeMethod(void*, F&&, Qt::Connection) { assert(false); }
};
struct LogEntry { QString time, type, message; };
struct Queue {
    std::deque<LogEntry> data;
    int size() const { return static_cast<int>(data.size()); }
    LogEntry head() const { return data.front(); }
    void dequeue() { data.pop_front(); }
    void enqueue(const LogEntry& row) { data.push_back(row); }
    void clear() { data.clear(); }
};
#define emit
struct DebugTab {
    int terminal = 0;
    int* m_debugTerminal = &terminal;
    int m_messageCount = std::numeric_limits<int>::max() - 1;
    int m_maxLines = 2;
    int visible = 0, published = 0, displayed = -1;
    quint64 m_pendingMessageEpoch = 0;
    bool m_messageDrainScheduled = false;
    std::mutex m_pendingMessageMutex, m_messageMutex;
    std::deque<std::pair<QString, QString>> m_pendingMessages;
    Queue m_logEntries;
    int thread() const { return 0; }
    void drainPendingMessages() { assert(false); }
    bool matchesFilter(const LogEntry& e) { return e.type.value == u"VISIBLE"; }
    void appendVisibleEntry(const LogEntry&) { ++visible; }
    void removeFirstVisibleEntry() { --visible; }
    void updateLogControls() { displayed = m_messageCount; }
    void rebuildFilteredView() { visible = 0; updateLogControls(); }
    void debugMessageAdded(const QString&, const QString&) { ++published; }
    void addDebugMessage(const QString&, const QString&);
    void clearTerminal();
};

@FUNCTIONS@

int main() {
    DebugTab tab;
    constexpr auto max = std::numeric_limits<int>::max();
    tab.addDebugMessage({u"fixture one"}, {u"VISIBLE"});
    assert(tab.displayed == max && tab.visible == 1);
    tab.addDebugMessage({u"fixture two"}, {u"HIDDEN"});
    tab.addDebugMessage({u"fixture three"}, {u"VISIBLE"});
    assert(tab.displayed == max && tab.m_messageCount == max);
    assert(tab.visible == 1 && tab.published == 3 && tab.m_logEntries.size() == 2);

    tab.clearTerminal();
    assert(tab.displayed == 0 && tab.m_messageCount == 0 && tab.visible == 0);
    tab.addDebugMessage({u"fixture four"}, {u"VISIBLE"});
    assert(tab.displayed == 1 && tab.visible == 1 && tab.published == 4);
}
"""


class DiagnosticCountTest(unittest.TestCase):
    def test_counts_saturate_without_stopping_messages_and_reset_after_clear(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        parts = []
        for name in ("addDebugMessage", "clearTerminal"):
            start = source.index(f"void DebugTab::{name}(")
            end = source.index("\n}\n", start) + 2
            parts.append(source[start:end])
        with TemporaryDirectory() as directory:
            work = Path(directory)
            unit, binary = work / "count.cpp", work / "count"
            unit.write_text(HARNESS.replace("@FUNCTIONS@", "\n".join(parts)), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            "-fsanitize=undefined", "-fno-sanitize-recover=undefined",
                            str(unit), "-o", str(binary)], cwd=work, check=True, timeout=30)
            subprocess.run([binary], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
