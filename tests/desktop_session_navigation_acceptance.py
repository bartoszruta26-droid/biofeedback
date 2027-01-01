#!/usr/bin/env python3
"""Exercise the desktop tab-availability callback without launching Qt."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / "src/gui/MainWindow.cpp").read_text(encoding="utf-8")
callback = source.split("const auto refreshSessionNavigation = [this]() {", 1)[1]
callback = callback.split("\n    };", 1)[0]
harness = r"""
#include <array>
#include <cassert>
#include <cstddef>
#include <cstdio>

struct QWidget {
    bool measuring = false, started = false, paused = false;
    bool isMeasurementActive() const { return measuring; }
    bool isTrainingActive() const { return started; }
    bool isTrainingPaused() const { return paused; }
};

struct Tabs {
    std::array<QWidget*, 6> pages;
    std::array<bool, 6> enabled{true, true, true, true, true, true};
    int indexOf(QWidget* page) const {
        for (std::size_t i = 0; i < pages.size(); ++i)
            if (pages[i] == page) return static_cast<int>(i);
        return -1;
    }
    void setTabEnabled(int index, bool value) {
        assert(index >= 0);
        enabled.at(static_cast<std::size_t>(index)) = value;
    }
};

struct Window {
    QWidget dashboard, patient, measurement, outline, training, diagnostics;
    Tabs tabWidget{{&dashboard, &patient, &measurement, &outline, &training, &diagnostics}};
    Tabs* m_tabWidget = &tabWidget;
    QWidget* m_patientTab = &patient;
    QWidget* m_measurementTab = &measurement;
    QWidget* m_trainingTab = &training;
    void refresh() {
@CALLBACK@
    }
};

int main() {
    Window window;
    // Keep using one instance to cover re-enabling, not just initialization.
    const std::array<std::array<bool, 6>, 9> cases{{
        {{false,false,false, true,true,true}},
        {{false,false,true, false,false,true}},
        {{true,false,true, false,false,false}},
        {{true,true,true, false,false,false}},
        {{false,true,true, false,false,true}},
        {{false,true,false, false,false,true}},
        {{true,true,false, false,false,false}},
        {{true,false,false, false,true,false}},
        {{false,false,false, true,true,true}},
    }};
    for (const auto& c : cases) {
        window.measurement.measuring = c[0];
        window.training.started = c[1];
        window.training.paused = c[2];
        window.refresh();
        const auto actual = window.tabWidget.enabled;
        const std::array<bool, 6> expected{true, c[3], c[4], true, c[5], true};
        if (actual != expected) {
            std::fprintf(stderr, "Unexpected availability: measure=%d start=%d pause=%d\n",
                         c[0], c[1], c[2]);
            return 1;
        }
    }
}
"""
with tempfile.TemporaryDirectory(prefix="biofeedback-tab-policy-") as work:
    src = Path(work) / "policy.cpp"
    binary = Path(work) / "policy"
    src.write_text(harness.replace("@CALLBACK@", callback), encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                    str(src), "-o", str(binary)], check=True, timeout=30)
    subprocess.run([str(binary)], check=True, timeout=10)
print("Desktop session navigation: 9 synthetic transitions passed")
