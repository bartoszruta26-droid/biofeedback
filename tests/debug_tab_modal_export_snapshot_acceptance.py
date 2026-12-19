"""Check diagnostic export uses the view from after a modal dialog."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class DiagnosticModalExportSnapshot(unittest.TestCase):
    def test_modal_export_uses_current_view_without_old_lines(self):
        source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        begin = source.index("bool DebugTab::exportLogsToFile(")
        end = source.index("\nvoid DebugTab::", begin)
        click = source.index("void DebugTab::onExportButtonClicked()")
        click_end = source.index("\nvoid DebugTab::", click)
        harness = r'''
#include <cassert>
#include <sstream>
#include <string>
#include <vector>
#include <iostream>

struct QString : std::string {
    using std::string::string;
    QString arg(const QString&) const { return *this; }
    QString toString() const { return *this; }
    bool isEmpty() const { return empty(); }
};
struct CurrentTime { QString toString(const char*) { return "2030-01-02 03:04:05"; } };
struct QDateTime { static CurrentTime currentDateTime() { return {}; } };
struct QIODevice { enum { WriteOnly=1, Text=2 }; };
struct QSaveFile {
    static inline int committed=0;
    static inline std::string saved;
    std::ostringstream contents;
    explicit QSaveFile(const QString&) {}
    bool open(int) { return true; }
    QString errorString() { return ""; }
    bool commit() { ++committed; saved=contents.str(); return true; }
};
struct QTextStream {
    enum { Ok }; QSaveFile* file;
    explicit QTextStream(QSaveFile* f) : file(f) {}
    template<class T> QTextStream& operator<<(const T& value) { file->contents << value; return *this; }
    // The extracted Qt5 export may configure its text encoding before writing.
    void setCodec(const char* encoding) { assert(std::string(encoding) == "UTF-8"); }
    void flush() {}
    int status() { return Ok; }
};
struct QMessageBox {
    static void information(void*, const QString&, const QString&) { assert(false); }
    static void critical(void*, const QString&, const QString&) { assert(false); }
};
struct Terminal { QString text; QString toPlainText() { return text; } };
struct Filter { QString name; QString currentData() { return name; } };
struct DebugTab {
    Terminal* m_debugTerminal;
    int m_visibleCount;
    Filter* m_filterCombo;
    std::vector<int> m_logEntries;
    QString tr(const char* text) { return text; }
    bool exportLogsToFile(const QString&);
    void onExportButtonClicked();
};
struct QFileDialog {
    static QString getSaveFileName(DebugTab* tab, const QString&, const QString&, const QString&) {
        tab->m_filterCombo->name = "ERROR";
        tab->m_debugTerminal->text = "Nowy fikcyjny wpis";
        tab->m_visibleCount = 1;
        return "fictional.txt";
    }
};
''' + source[begin:end] + source[click:click_end] + r'''
int main() {
    Filter filter{"INFO"};
    Terminal terminal{"Stare fikcyjne wpisy"};
    DebugTab pane{&terminal, 2, &filter, {1, 2, 3}};
    pane.onExportButtonClicked();
    assert(QSaveFile::committed==1);
    assert(QSaveFile::saved==
        "=== Debug Log Export ===\nDate: 2030-01-02 03:04:05\nFilter: ERROR\n"
        "Visible messages: 1\nRetained messages: 3\n\nNowy fikcyjny wpis");
}
'''
        with tempfile.TemporaryDirectory(prefix="biofeedback-export-header-") as folder:
            code = Path(folder) / "header.cpp"
            output = Path(folder) / "header"
            code.write_text(harness, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                            "-Werror", code, "-o", output], check=True, timeout=45)
            subprocess.run([output], check=True, timeout=10)


if __name__ == "__main__":
    unittest.main()
