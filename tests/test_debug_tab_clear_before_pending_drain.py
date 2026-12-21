"""Check a queued diagnostic drain survives a clear without replaying old logs."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"

HARNESS = r"""
#include <cassert>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

using QString = std::string;
using quint64 = std::uint64_t;
struct QThread {
    static inline int worker = 0;
    static int currentThread() { return worker; }
};
namespace Qt { enum { QueuedConnection }; }
struct QMetaObject {
    static inline std::deque<std::function<void()>> posted;
    static void invokeMethod(void*, std::function<void()> callback, int) {
        posted.push_back(std::move(callback));
    }
};
struct DebugTab {
    struct PendingLogMessage { QString message, type; };
    std::mutex m_pendingMessageMutex, m_messageMutex;
    int m_messageCount = 0;
    std::deque<int> m_logEntries;
    int rebuilds = 0;
    void rebuildFilteredView() { visible.clear(); ++rebuilds; }
    void clearTerminal();
    std::deque<PendingLogMessage> m_pendingMessages;
    quint64 m_pendingMessageEpoch = 0;
    bool m_messageDrainScheduled = false;
    std::vector<std::pair<QString, QString>> visible;
    int thread() const { return 0; }
    void addDebugMessage(const QString&, const QString&);
    void drainPendingMessages();
};
@METHODS@

void sendFromProducer(DebugTab& tab, const QString& message, const QString& type) {
    QThread::worker = 1;
    tab.addDebugMessage(message, type);
    QThread::worker = 0;
}
void runOneGuiEvent() {
    assert(QMetaObject::posted.size() == 1);
    auto next = std::move(QMetaObject::posted.front());
    QMetaObject::posted.pop_front();
    next();
}
int main() {
    DebugTab tab;
    sendFromProducer(tab, "Stary wpis", "INFO");
    assert(QMetaObject::posted.size() == 1 && tab.m_messageDrainScheduled);
    tab.clearTerminal();
    assert(tab.m_pendingMessages.empty() && tab.rebuilds == 1);
    sendFromProducer(tab, "Nowy wpis", "WARNING");
    assert(QMetaObject::posted.size() == 1 && tab.m_messageDrainScheduled);
    runOneGuiEvent();
    assert((tab.visible == std::vector<std::pair<QString, QString>>{{"Nowy wpis", "WARNING"}}));
    assert(!tab.m_messageDrainScheduled && tab.m_pendingMessages.empty());
    assert(QMetaObject::posted.empty());
}
"""


class QueuedDiagnosticClearTest(unittest.TestCase):
    def test_clear_before_posted_drain_delivers_only_a_new_entry(self):
        source = SOURCE.read_text(encoding="utf-8")
        producer_start = source.index("void DebugTab::addDebugMessage(")
        producer_stop = source.index("\n    {\n", producer_start)
        drain_start = source.index("void DebugTab::drainPendingMessages()")
        drain_stop = source.index("\nvoid DebugTab::clearTerminal()", drain_start)
        clear_start = drain_stop + 1
        clear_stop = source.index("\nbool DebugTab::exportLogsToFile", clear_start)
        methods = (
            source[producer_start:producer_stop]
            + "\n    visible.emplace_back(message, type);\n}\n"
            + source[drain_start:drain_stop]
            + source[clear_start:clear_stop]
        )
        with TemporaryDirectory(prefix="biofeedback-diag-clear-") as work:
            root = Path(work)
            probe, binary = root / "probe.cpp", root / "probe"
            probe.write_text(HARNESS.replace("@METHODS@", methods), encoding="utf-8")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                 "-Werror", str(probe), "-o", str(binary)],
                cwd=work, check=True, timeout=30,
            )
            subprocess.run([binary], cwd=work, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
