"""Check the actual diagnostic export header with synthetic visible log text."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class DiagnosticExportHeader(unittest.TestCase):
    def test_visible_and_retained_counts_are_distinct(self):
        source = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        begin = source.index("bool DebugTab::exportLogsToFile(")
        end = source.index("\nvoid DebugTab::", begin)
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
    void flush() {}
    int status() { return Ok; }
};
struct QMessageBox {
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
};
''' + source[begin:end] + r'''
int main() {
    Filter filter{"WARNING"};
    Terminal terminal{"Fikcyjny wpis A\nFikcyjny wpis B"};
    DebugTab pane{&terminal, 2, &filter, {100, 200, 300, 400, 500}};
    assert(pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::saved ==
        "=== Debug Log Export ===\nDate: 2030-01-02 03:04:05\nFilter: WARNING\n"
        "Visible messages: 2\nRetained messages: 5\n\nFikcyjny wpis A\nFikcyjny wpis B");
    filter.name="debug";
    terminal.text="Fikcyjny wpis C";
    pane.m_visibleCount=1;
    assert(pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::saved.find("Filter: debug\nVisible messages: 1\nRetained messages: 5\n\n"
        "Fikcyjny wpis C") != std::string::npos);
    pane.m_visibleCount=0;
    assert(!pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::committed==2);
    std::cout << "3 diagnostic header cases passed\n";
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
