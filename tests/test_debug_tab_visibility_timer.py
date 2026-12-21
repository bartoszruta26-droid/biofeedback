"""Exercise the diagnostic display timer without a Qt window or a device."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <initializer_list>
#include <vector>

struct QShowEvent {};
struct QHideEvent {};
struct QWidget {
    bool visible = false;
    int showCalls = 0, hideCalls = 0;
    void showEvent(QShowEvent*) { visible = true; ++showCalls; }
    void hideEvent(QHideEvent*) { visible = false; ++hideCalls; }
};
struct Timer {
    bool active = false;
    int ticks = 0;
    void start() { active = true; }
    void stop() { active = false; }
    void simulatedTick() { if (active) ++ticks; }
};
struct DebugTab : QWidget {
    Timer timer;
    Timer* m_sensorUiTimer = &timer;
    void showEvent(QShowEvent*);
    void hideEvent(QHideEvent*);
};

@SOURCE@

int main() {
    DebugTab tab;
    QShowEvent show;
    QHideEvent hide;
    tab.timer.simulatedTick();
    assert(tab.timer.ticks == 0);
    for (int turn : {1, 2, 3}) {
        tab.showEvent(&show);
        assert(tab.visible && tab.timer.active && tab.showCalls == turn);
        tab.timer.simulatedTick();
        assert(tab.timer.ticks == turn);
        tab.hideEvent(&hide);
        assert(!tab.visible && !tab.timer.active && tab.hideCalls == turn);
        tab.timer.simulatedTick();
        assert(tab.timer.ticks == turn);
    }
}
"""


@unittest.skipUnless(shutil.which("c++"), "C++ compiler required")
class DiagnosticVisibilityTimerTest(unittest.TestCase):
    def test_only_a_visible_diagnostics_tab_keeps_its_display_timer_active(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = src.index("void DebugTab::showEvent(")
        end = src.index("\nvoid DebugTab::onSensorDataReceived(", start)
        with TemporaryDirectory() as work:
            folder = Path(work)
            cpp = folder / "visibility.cpp"
            output = folder / "visibility"
            cpp.write_text(HARNESS.replace("@SOURCE@", src[start:end]), encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", str(cpp), "-o", str(output)],
                cwd=folder, check=True, timeout=30
            )
            subprocess.run([output], cwd=folder, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
