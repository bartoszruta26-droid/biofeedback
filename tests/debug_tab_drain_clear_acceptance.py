"""Verify diagnostic log batch ordering and clear/re-entry with isolated C++ stubs."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(
        encoding="utf-8"
    )

    def method(name):
        start = source.index("void DebugTab::" + name + "()")
        return source[start:source.index("\n}", start) + 2]

    fixture = r'''
#include <cassert>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <string>
#include <vector>
using quint64 = std::uint64_t;
struct QThread { static int currentThread() {return 1;} };
namespace Qt {enum {QueuedConnection};}
struct QMetaObject {
    static std::deque<std::function<void()>> posted;
    static void invokeMethod(void*, std::function<void()> fn, int) {posted.push_back(fn);}
};
std::deque<std::function<void()>> QMetaObject::posted;
struct DebugTab {
    struct PendingLogMessage {std::string message,type;};
    std::mutex m_pendingMessageMutex,m_messageMutex;
    std::deque<PendingLogMessage> m_pendingMessages;
    quint64 m_pendingMessageEpoch=0;
    bool m_messageDrainScheduled=true;
    std::vector<std::string> m_logEntries;
    unsigned m_messageCount=0, rebuilt=0;
    bool clearDuringDelivery=false;
    int thread() const {return 1;}
    void clearTerminal();
    void drainPendingMessages();
    void rebuildFilteredView() {++rebuilt;}
    void addDebugMessage(const std::string& message,const std::string&) {
        m_logEntries.push_back(message);
        ++m_messageCount;
        if(clearDuringDelivery && message=="old-128"){
            clearTerminal();
            assert(m_messageDrainScheduled);
            m_pendingMessages.push_back({"fresh","INFO"});
        }
    }
};
''' + method("clearTerminal") + "\n" + method("drainPendingMessages") + r'''
void runQueued() {
    auto fn=std::move(QMetaObject::posted.front());
    QMetaObject::posted.pop_front();
    fn();
}
void seed(DebugTab& d) {
    for(unsigned i=0;i<129;++i)d.m_pendingMessages.push_back({"old-"+std::to_string(i),"INFO"});
}
int main(){
    DebugTab batch; seed(batch); batch.drainPendingMessages();
    assert(batch.m_logEntries.size()==128 && batch.m_pendingMessages.size()==1);
    assert(batch.m_messageDrainScheduled && QMetaObject::posted.size()==1);
    runQueued();
    assert(batch.m_logEntries.size()==129 && batch.m_logEntries.back()=="old-128");
    assert(!batch.m_messageDrainScheduled && QMetaObject::posted.empty());
    DebugTab cleared;
    for(unsigned i=0;i<257;++i)cleared.m_pendingMessages.push_back({"old-"+std::to_string(i),"INFO"});
    cleared.clearDuringDelivery=true;
    cleared.drainPendingMessages();
    assert(cleared.m_logEntries.size()==128 && cleared.m_pendingMessages.size()==129);
    assert(QMetaObject::posted.size()==1);
    runQueued();
    assert(cleared.rebuilt==1 && cleared.m_logEntries.empty() && cleared.m_messageCount==0);
    assert(cleared.m_pendingMessages.size()==1 && QMetaObject::posted.size()==1);
    runQueued();
    assert((cleared.m_logEntries==std::vector<std::string>{"fresh"}));
    assert(cleared.m_messageCount==1 && !cleared.m_messageDrainScheduled);
}
'''
    with tempfile.TemporaryDirectory(prefix="biofeedback-debug-drain-") as work:
        source_path = Path(work) / "fixture.cpp"
        binary = Path(work) / "fixture"
        source_path.write_text(fixture, encoding="utf-8")
        subprocess.run(
            [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
             "-Werror", str(source_path), "-o", str(binary)], check=True, timeout=60,
        )
        subprocess.run([str(binary)], check=True, timeout=5)
        print("Two synthetic diagnostic drain scenarios passed.")


if __name__ == "__main__":
    main()
