"""Run the actual diagnostic toggle and control logic with isolated UI stubs."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest


SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


class DiagnosticAutoScrollTests(unittest.TestCase):
    def test_toggle_only_moves_view_when_enabled(self):
        src = SOURCE.read_text(encoding="utf-8")

        def method(signature):
            start = src.index(signature)
            stop = src.index("\nvoid DebugTab::", start + len(signature))
            return src[start:stop]

        harness = r"""
#include <cassert>
#include <string>
#include <vector>

struct QString : std::string {
    using std::string::string;
    QString arg(int number) const {
        QString out = *this;
        const auto start = out.find('%');
        assert(start != npos);
        out.replace(start, 2, std::to_string(number));
        return out;
    }
};
#define QStringLiteral(x) QString(x)
QString tr(const char* x) { return x; }
struct QSettings {
    enum Format { IniFormat };
    enum Scope { UserScope };
    static inline std::vector<bool> saved;
    QSettings(Format, Scope, QString application, QString group) {
        assert(application == "Biofeedback" && group == "DebugTab");
    }
    void setFallbacksEnabled(bool enable) { assert(!enable); }
    void setValue(QString key, bool value) {
        assert(key == "view/autoScroll");
        saved.push_back(value);
    }
};
struct Label { QString text; void setText(QString value) { text = value; } };
struct Button { bool enabled = false; void setEnabled(bool value) { enabled = value; } };
struct Scroll {
    int value = 2, destination = 7, changes = 0;
    int maximum() const { return destination; }
    void setValue(int next) { value = next; ++changes; }
};
struct Terminal {
    Scroll bar;
    QString placeholder;
    QString placeholderText() const { return placeholder; }
    void setPlaceholderText(QString text) { placeholder = text; }
    Scroll* verticalScrollBar() { return &bar; }
};
struct Entries : std::vector<int> {
    bool isEmpty() const { return empty(); }
    int size() const { return static_cast<int>(std::vector<int>::size()); }
};
struct DebugTab {
    Label count;
    Button clear, exportButton;
    Terminal terminal;
    int m_visibleCount = 2;
    bool m_autoScroll = false;
    Entries m_logEntries{{0, 1, 2, 3}};
    Label* m_lblMessageCount = &count;
    Button* m_btnClear = &clear;
    Button* m_btnExport = &exportButton;
    Terminal* m_debugTerminal = &terminal;
    void updateLogControls();
    void onAutoScrollToggled(bool);
};
"""
        calls = r"""
int main() {
    DebugTab tab;
    tab.onAutoScrollToggled(false);
    assert(tab.terminal.bar.value == 2 && tab.terminal.bar.changes == 0);

    tab.onAutoScrollToggled(true);
    assert(tab.terminal.bar.value == 7 && tab.terminal.bar.changes == 1);
    assert(tab.count.text == "Widoczne: 2 / 4");
    assert(tab.clear.enabled && tab.exportButton.enabled);

    tab.terminal.bar.value = 4;
    tab.terminal.bar.destination = 9;
    tab.onAutoScrollToggled(false);
    tab.updateLogControls();
    assert(tab.terminal.bar.value == 4 && tab.terminal.bar.changes == 1);
    assert(tab.count.text == "Widoczne: 2 / 4");
    assert((QSettings::saved == std::vector<bool>{false, true, false}));
}
"""
        with TemporaryDirectory() as work:
            folder = Path(work)
            probe = folder / "probe.cpp"
            probe.write_text(
                harness + method("void DebugTab::updateLogControls()")
                + method("void DebugTab::onAutoScrollToggled(bool checked)") + calls,
                encoding="utf-8",
            )
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(probe), "-o", str(folder / "probe")],
                cwd=folder, check=True, timeout=30,
            )
            subprocess.run([str(folder / "probe")], cwd=folder, check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
