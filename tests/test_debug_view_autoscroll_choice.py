"""Check the diagnostic auto-scroll choice without Qt or real settings."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string_view>
#include <vector>

#define QStringLiteral(value) value

bool persisted = false;
bool fallbackAllowed = true;
int writes = 0;
std::vector<bool> displayed;

struct QSettings {
    enum Format { IniFormat };
    enum Scope { UserScope };
    QSettings(Format, Scope, std::string_view org, std::string_view app) {
        assert(org == "Biofeedback" && app == "DebugTab");
        fallbackAllowed = true;
    }
    void setFallbacksEnabled(bool enabled) { fallbackAllowed = enabled; }
    void setValue(std::string_view key, bool value) {
        assert(key == "view/autoScroll");
        assert(!fallbackAllowed);
        persisted = value;
        ++writes;
    }
};

struct DebugTab {
    bool m_autoScroll = false;
    void onAutoScrollToggled(bool checked);
    void updateLogControls() {
        assert(writes == static_cast<int>(displayed.size()) + 1);
        assert(m_autoScroll == persisted);
        displayed.push_back(m_autoScroll);
    }
};

@FUNCTION@

int main() {
    DebugTab tab;
    tab.onAutoScrollToggled(true);
    assert(tab.m_autoScroll && persisted);
    tab.onAutoScrollToggled(false);
    assert(!tab.m_autoScroll && !persisted);
    tab.onAutoScrollToggled(true);
    assert(tab.m_autoScroll && persisted);
    assert((displayed == std::vector<bool>{true, false, true}));
}
"""


class AutoScrollChoiceTest(unittest.TestCase):
    def test_updates_the_control_from_the_fresh_choice_not_the_old_value(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = src.index("void DebugTab::onAutoScrollToggled(")
        end = src.index("\n}\n", start) + 2
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "toggle.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@FUNCTION@", src[start:end]), encoding="utf-8")
            subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                            str(path), "-o", str(binary)], check=True, timeout=30)
            subprocess.run([binary], cwd=tmp, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
