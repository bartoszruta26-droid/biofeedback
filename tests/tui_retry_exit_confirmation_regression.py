"""Run the TUI retry/discard key cases with synthetic pending data, without curses or I/O."""
from pathlib import Path
import os
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "src/tui/main.cpp").read_text(encoding="utf-8")
start = source.index("        case 'q':\n        case 'Q':\n        case 27: {")
end = source.index("        default:", start)
blocks = source[start:end]
fixture = r'''
#include <cassert>
#include <mutex>
#include <string>
#include <vector>
struct Session {
    std::mutex mutex;
    struct Values { bool isEmpty() const { return true; } } measurementSamples;
    int measurementDroppedCount = 0;
    bool sessionNeedsSave = true, sessionReplayUnsafe = false, sessionSaveAttempted = false;
};
struct Serial { void disconnect() {} };
void stopTrainingForArchive(Session&) {}
void saveMeasurementSession(Session&, int) {}
struct App {
    Session live;
    Serial serial;
    int dummy = 0, *apiClient = &dummy;
    int saveCalls = 0;
    bool allowSave = false, exitPending = true, discardArmed = false;
    bool running = true, forcedExit = false;
    std::string exitWarning = "synthetic pending";
    void saveTrainingSession(Session& s, int) {
        ++saveCalls;
        if (allowSave) s.sessionNeedsSave = false;
    }
    void key(int key) {
        switch (key) {
''' + blocks + r'''
        default: break;
        }
    }
};
int main() {
    for (int retry : std::vector<int>{'q', 'Q', 27}) {
        App fails;
        fails.key('x');
        assert(fails.running && fails.discardArmed && !fails.forcedExit);
        fails.key(retry);
        assert(fails.saveCalls == 1 && fails.running && fails.exitPending && !fails.discardArmed);
        const auto firstNotice = fails.exitWarning;
        fails.key('X');
        assert(fails.running && fails.discardArmed && !fails.forcedExit &&
               fails.exitWarning != firstNotice);
        fails.key('x');
        assert(!fails.running && fails.forcedExit && fails.saveCalls == 1);
        App succeeds;
        succeeds.key('X');
        succeeds.allowSave = true;
        succeeds.key(retry);
        assert(succeeds.saveCalls == 1 && !succeeds.running && !succeeds.exitPending &&
               !succeeds.discardArmed && !succeeds.forcedExit);
    }
}
'''

with tempfile.TemporaryDirectory(prefix="biofeedback-tui-retry-") as directory:
    code = Path(directory) / "retry.cpp"
    program = Path(directory) / "retry"
    code.write_text(fixture, encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                    str(code), "-o", str(program)], check=True, timeout=45)
    subprocess.run([str(program)], check=True, timeout=5)
    print("6 isolated retry scenarios passed")
