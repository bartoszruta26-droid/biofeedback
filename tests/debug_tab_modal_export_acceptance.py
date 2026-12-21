"""Check the post-dialog export decision with isolated Qt stand-ins."""
import os
from pathlib import Path
import subprocess
import tempfile


def main():
    source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(
        encoding="utf-8"
    )
    start = source.index("void DebugTab::onExportButtonClicked()")
    production = source[start:source.index("\n}", start) + 2]
    fixture = r'''
#include <cassert>
#include <string>
struct QString : std::string {
    using std::string::string;
    bool isEmpty() const { return empty(); }
};
QString tr(const char* value) { return QString(value); }
struct DebugTab {
    int m_visibleCount=2, writes=0, notices=0;
    bool cancel=false, cleared=false;
    QString name, notice;
    void exportLogsToFile(const QString& n) { ++writes; name=n; }
    void onExportButtonClicked();
};
struct QFileDialog {
    static QString getSaveFileName(DebugTab* tab,const QString&,const QString&,const QString&) {
        if(tab->cleared)tab->m_visibleCount=0;
        return tab->cancel ? QString() : QString("fictional.txt");
    }
};
struct QMessageBox {
    static void information(DebugTab* tab,const QString&,const QString& message) {
        ++tab->notices;tab->notice=message;
    }
};
''' + production + r'''
int main() {
    DebugTab cleared; cleared.cleared=true; cleared.onExportButtonClicked();
    assert(cleared.writes==0 && cleared.notices==1);
    assert(cleared.notice.find("Nie zapisano pliku")!=std::string::npos);
    DebugTab canceled; canceled.cancel=true; canceled.cleared=true;
    canceled.onExportButtonClicked();
    assert(canceled.writes==0 && canceled.notices==0);
    DebugTab visible; visible.onExportButtonClicked();
    assert(visible.writes==1 && visible.notices==0 && visible.name=="fictional.txt");
}
'''
    with tempfile.TemporaryDirectory(prefix="biofeedback-modal-export-") as work:
        cpp = Path(work) / "fixture.cpp"
        binary = Path(work) / "fixture"
        cpp.write_text(fixture, encoding="utf-8")
        subprocess.run([os.environ.get("CXX","c++"),"-std=c++17","-Wall","-Wextra",
                        "-Werror",str(cpp),"-o",str(binary)], check=True, timeout=60)
        subprocess.run([str(binary)], check=True, timeout=5)
        print("Three synthetic export-dialog outcomes passed.")


if __name__ == "__main__":
    main()
