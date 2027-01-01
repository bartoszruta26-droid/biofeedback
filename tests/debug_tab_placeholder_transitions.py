"""Run the real diagnostic empty-state renderer with a recording Qt stub."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class DiagnosticPlaceholderTest(unittest.TestCase):
    def test_state_transitions_update_the_hint_only_when_needed(self):
        source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("void DebugTab::updateLogControls()")
        end = source.index("\nvoid DebugTab::rebuildFilteredView()", start)
        harness = r'''
#include <cassert>
#include <string>
struct QString : std::string {
    using std::string::string;
    QString arg(unsigned) const { return *this; }
};
struct Label { void setText(const QString&) {} };
struct Button { bool enabled=false; void setEnabled(bool b){enabled=b;} };
struct Log { unsigned n=0; bool isEmpty() const{return n==0;} unsigned size() const{return n;} };
struct Scroll {int maximum(){return 0;} void setValue(int){}};
struct Terminal {
    unsigned changes=0;
    QString hint;
    Scroll scroll;
    const QString& placeholderText(){return hint;}
    void setPlaceholderText(const QString& t){hint=t;++changes;}
    Scroll* verticalScrollBar(){return &scroll;}
};
struct DebugTab {
    Label* m_lblMessageCount;
    Button* m_btnClear;
    Button* m_btnExport;
    Terminal* m_debugTerminal;
    Log m_logEntries;
    unsigned m_visibleCount=0;
    bool m_autoScroll=false;
    QString tr(const char* s){return s;}
    void updateLogControls();
};
''' + source[start:end] + r'''
int main() {
    Label label; Button clear, exportButton; Terminal view;
    DebugTab tab{&label,&clear,&exportButton,&view,{}};
    tab.updateLogControls();
    tab.updateLogControls();
    assert(view.changes==1 && view.hint=="Brak wpisów diagnostycznych.");
    assert(!clear.enabled && !exportButton.enabled);
    tab.m_logEntries.n=5;
    tab.updateLogControls();
    tab.updateLogControls();
    assert(view.changes==2 && view.hint=="Żaden wpis nie pasuje do filtrów.");
    assert(clear.enabled && !exportButton.enabled);
    tab.m_visibleCount=1;
    tab.updateLogControls();
    assert(view.changes==2 && clear.enabled && exportButton.enabled);
    tab.m_visibleCount=0;
    tab.m_logEntries.n=0;
    tab.updateLogControls();
    assert(view.changes==3 && view.hint=="Brak wpisów diagnostycznych.");
    assert(!clear.enabled && !exportButton.enabled);
}
'''
        with tempfile.TemporaryDirectory(prefix="biofeedback-empty-hint-") as folder:
            cpp = Path(folder) / "hint.cpp"
            executable = Path(folder) / "hint-test"
            cpp.write_text(harness, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", cpp, "-o", executable], check=True, timeout=45)
            subprocess.run([executable], check=True, timeout=10)


if __name__ == "__main__":
    unittest.main()
