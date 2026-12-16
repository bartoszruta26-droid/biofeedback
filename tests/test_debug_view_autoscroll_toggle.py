"""Check automatic diagnostics scrolling with synthetic view controls."""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest


ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string>
#include <vector>

struct QString {
    std::string value;
    QString arg(int n) const {
        std::string fitted=value;
        auto i=fitted.find("%1");
        if (i==std::string::npos) i=fitted.find("%2");
        if (i!=std::string::npos) fitted.replace(i,2,std::to_string(n));
        return {fitted};
    }
    bool operator!=(const QString& b) const { return value!=b.value; }
};
QString tr(const char* v) { return {v}; }
struct Label { QString value; void setText(QString v) { value=v; } };
struct Button { bool enabled=false; void setEnabled(bool v) { enabled=v; } };
struct Log { int total=3; int size() { return total; } bool isEmpty() { return total==0; } };
struct Scrollbar {
    int position=12, limit=80, writes=0;
    int maximum() const { return limit; }
    void setValue(int v) { position=v; ++writes; }
};
struct View {
    Scrollbar bar;
    QString hint{};
    QString placeholderText() const { return hint; }
    void setPlaceholderText(QString v) { hint=v; }
    Scrollbar* verticalScrollBar() { return &bar; }
};
struct DebugTab {
    Label label;
    Button clear, exportBtn;
    View view;
    Label* m_lblMessageCount=&label;
    Button* m_btnClear=&clear;
    Button* m_btnExport=&exportBtn;
    View* m_debugTerminal=&view;
    Log m_logEntries;
    int m_visibleCount=2;
    bool m_autoScroll=false;
    void updateLogControls();
};
"""
CHECK = r"""
int main() {
    DebugTab t;
    auto& bar=t.view.bar;
    t.updateLogControls();
    assert(bar.position==12 && bar.writes==0);
    assert(t.label.value.value=="Widoczne: 2 / 3");
    assert(t.clear.enabled && t.exportBtn.enabled);

    t.m_autoScroll=true;
    t.updateLogControls();
    assert(bar.position==80 && bar.writes==1);
    assert(t.label.value.value=="Widoczne: 2 / 3");

    bar.limit=105;
    t.m_visibleCount=1;
    t.updateLogControls();
    assert(bar.position==105 && bar.writes==2);
    assert(t.label.value.value=="Widoczne: 1 / 3");

    t.m_autoScroll=false;
    bar.position=9;
    t.m_visibleCount=0;
    t.updateLogControls();
    assert(bar.position==9 && bar.writes==2);
    assert(t.label.value.value=="Widoczne: 0 / 3");
    assert(t.clear.enabled && !t.exportBtn.enabled);
}
"""


@unittest.skipUnless(shutil.which("c++"), "requires C++ compiler")
class DiagnosticsScrollControlTests(unittest.TestCase):
    def test_current_scroll_limit_applies_only_when_automatic_scrolling_is_on(self):
        cpp = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = cpp.index("void DebugTab::updateLogControls()")
        end = cpp.index("\nvoid DebugTab::rebuildFilteredView()", start)
        with tempfile.TemporaryDirectory() as work:
            root = Path(work)
            unit = root / "check.cpp"
            binary = root / "check"
            unit.write_text(HARNESS + cpp[start:end] + CHECK, encoding="utf-8")
            built = subprocess.run(["c++", "-std=c++17", unit, "-o", binary], cwd=root,
                                   capture_output=True, text=True, timeout=30)
            self.assertEqual(built.returncode, 0, built.stderr)
            ran = subprocess.run([binary], cwd=root, capture_output=True, text=True, timeout=10)
            self.assertEqual(ran.returncode, 0, ran.stderr)


if __name__ == "__main__":
    unittest.main()
