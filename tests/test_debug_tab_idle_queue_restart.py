"""Check that the diagnostic queue starts again after becoming idle."""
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
    std::mutex m_pendingMessageMutex;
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
    sendFromProducer(tab, "Pierwszy", "INFO");
    sendFromProducer(tab, "Drugi", "DEBUG");
    assert(tab.visible.empty() && tab.m_messageDrainScheduled);
    runOneGuiEvent();
    assert((tab.visible == std::vector<std::pair<QString, QString>>{
        {"Pierwszy", "INFO"}, {"Drugi", "DEBUG"}}));
    assert(!tab.m_messageDrainScheduled && QMetaObject::posted.empty());

    sendFromProducer(tab, "Trzeci", "WARNING");
    assert(tab.visible.size() == 2 && tab.m_messageDrainScheduled);
    runOneGuiEvent();
    assert((tab.visible == std::vector<std::pair<QString, QString>>{
        {"Pierwszy", "INFO"}, {"Drugi", "DEBUG"}, {"Trzeci", "WARNING"}}));
    assert(!tab.m_messageDrainScheduled && tab.m_pendingMessages.empty());
    assert(QMetaObject::posted.empty());
}
"""


class DiagnosticQueueRestartTest(unittest.TestCase):
    def test_idle_queue_posts_a_new_event_without_replaying_messages(self):
        source = SOURCE.read_text(encoding="utf-8")
        producer_start = source.index("void DebugTab::addDebugMessage(")
        producer_stop = source.index("\n    {\n", producer_start)
        drain_start = source.index("void DebugTab::drainPendingMessages()")
        drain_stop = source.index("\nvoid DebugTab::clearTerminal()", drain_start)
        methods = (
            source[producer_start:producer_stop]
            + "\n    visible.emplace_back(message, type);\n}\n"
            + source[drain_start:drain_stop]
        )
        with TemporaryDirectory(prefix="biofeedback-diag-restart-") as work:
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
