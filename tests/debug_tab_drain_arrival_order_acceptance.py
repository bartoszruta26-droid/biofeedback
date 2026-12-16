"""Verify FIFO diagnostic delivery if new synthetic entries arrive during a batch."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    root = Path(__file__).resolve().parents[1]
    source = (root / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
    start = source.index("void DebugTab::drainPendingMessages()")
    end = source.index("\nvoid DebugTab::clearTerminal()", start)
    fixture = r'''
#include <cassert>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
using quint64 = std::uint64_t;
namespace Qt { enum { QueuedConnection }; }
struct QMetaObject {
    static inline std::deque<std::function<void()>> posted;
    static void invokeMethod(void*, std::function<void()> next, int) {
        posted.push_back(std::move(next));
    }
};
struct DebugTab {
    struct PendingLogMessage { int message; std::string type; };
    std::mutex m_pendingMessageMutex;
    std::deque<PendingLogMessage> m_pendingMessages;
    quint64 m_pendingMessageEpoch = 0;
    bool m_messageDrainScheduled = true;
    std::vector<int> visible;
    bool added = false;
    void drainPendingMessages();
    void addDebugMessage(int message, const std::string& type) {
        assert(type == "INFO" || type == "DEMO");
        visible.push_back(message);
        if (!added) {
            added = true;
            std::lock_guard<std::mutex> lock(m_pendingMessageMutex);
            assert(m_messageDrainScheduled);
            m_pendingMessages.push_back({130, "DEMO"});
        }
    }
};
''' + source[start:end] + r'''
int main() {
    DebugTab tab;
    for (int i = 0; i < 130; ++i) tab.m_pendingMessages.push_back({i, "INFO"});
    tab.drainPendingMessages();
    assert(tab.visible.size() == 128);
    assert(tab.m_pendingMessages.size() == 3 && QMetaObject::posted.size() == 1);
    assert(tab.m_messageDrainScheduled);
    auto next = std::move(QMetaObject::posted.front());
    QMetaObject::posted.pop_front();
    next();
    assert(tab.visible.size() == 131);
    for (int i = 0; i < 131; ++i) assert(tab.visible.at(i) == i);
    assert(tab.m_pendingMessages.empty() && QMetaObject::posted.empty());
    assert(!tab.m_messageDrainScheduled);
}
'''
    with tempfile.TemporaryDirectory(prefix="biofeedback-diag-fifo-") as work:
        path = Path(work) / "probe.cpp"
        binary = Path(work) / "probe"
        path.write_text(fixture, encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                        "-Werror", str(path), "-o", str(binary)], cwd=work, check=True, timeout=30)
        subprocess.run([str(binary)], cwd=work, check=True, timeout=5)
    print("131 synthetic messages preserved FIFO ordering across two batches.")


if __name__ == "__main__":
    main()
