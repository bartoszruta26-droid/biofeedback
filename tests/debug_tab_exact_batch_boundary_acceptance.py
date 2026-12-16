"""Check exact diagnostic drain batch boundaries without Qt or real log entries."""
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
    void drainPendingMessages();
    void addDebugMessage(int message, const std::string& type) {
        assert(type == "INFO" || type == "DEMO");
        visible.push_back(message);
    }
};
''' + source[start:end] + r'''
int main() {
    for (int count : {0, 1, 127, 128, 129, 256}) {
        DebugTab tab;
        assert(QMetaObject::posted.empty());
        for (int i = 0; i < count; ++i)
            tab.m_pendingMessages.push_back({i, "INFO"});
        tab.drainPendingMessages();
        const int firstBatch = count <= 128 ? count : 128;
        assert(tab.visible.size() == static_cast<std::size_t>(firstBatch));
        const bool needsAnother = count > 128;
        assert(tab.m_messageDrainScheduled == needsAnother);
        assert(QMetaObject::posted.size() == (needsAnother ? 1u : 0u));
        if (needsAnother) {
            auto next = std::move(QMetaObject::posted.front());
            QMetaObject::posted.pop_front();
            next();
        }
        assert(tab.visible.size() == static_cast<std::size_t>(count));
        for (int i = 0; i < count; ++i)
            assert(tab.visible.at(i) == i);
        assert(tab.m_pendingMessages.empty() && QMetaObject::posted.empty());
        assert(!tab.m_messageDrainScheduled);
    }
}
'''
    with tempfile.TemporaryDirectory(prefix="biofeedback-diag-boundary-") as work:
        path = Path(work) / "probe.cpp"
        binary = Path(work) / "probe"
        path.write_text(fixture, encoding="utf-8")
        subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                        "-Werror", str(path), "-o", str(binary)], cwd=work, check=True, timeout=30)
        subprocess.run([str(binary)], cwd=work, check=True, timeout=5)
    print("Six synthetic queue sizes preserve exact dispatch boundaries and release the drain.")


if __name__ == "__main__":
    main()
