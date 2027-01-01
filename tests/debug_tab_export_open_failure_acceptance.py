"""Check export reporting with a synthetic target-open failure and no filesystem writes."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class DiagnosticExportOpenFailure(unittest.TestCase):
    def test_open_failure_leaves_view_intact_for_explicit_retry(self):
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
    QString arg(const QString& detail) const {
        QString result = *this;
        result.replace(result.find("%1"), 2, detail);
        return result;
    }
    QString toString() const { return *this; }
};
struct CurrentTime { QString toString(const char*) { return "2030-01-02 03:04:05"; } };
struct QDateTime { static CurrentTime currentDateTime() { return {}; } };
struct QIODevice { enum { WriteOnly=1, Text=2 }; };
struct QSaveFile {
    static inline int committed=0;
    static inline bool failOpen=true;
    static inline int opened=0;
    static inline std::string saved;
    std::ostringstream contents;
    explicit QSaveFile(const QString&) {}
    bool open(int mode) { assert(mode == 3); ++opened; return !failOpen; }
    QString errorString() { return "blocked synthetic path"; }
    bool commit() { ++committed; saved=contents.str(); return true; }
};
struct QTextStream {
    enum { Ok, Failed }; QSaveFile* file;
    static inline int created=0;
    explicit QTextStream(QSaveFile* f) : file(f) { ++created; }
    template<class T> QTextStream& operator<<(const T& value) { file->contents << value; return *this; }
    void flush() {}
    int status() { return Ok; }
};
struct QMessageBox {
    static inline int errors=0;
    static void critical(void*, const QString&, const QString& message) {
        assert(message.find("Nie można zapisać pliku: blocked synthetic path")!=std::string::npos);
        ++errors;
    }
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
    Terminal terminal{"Fikcyjny wpis"};
    DebugTab pane{&terminal, 1, &filter, {1, 2}};
    QSaveFile::saved="poprzedni zapis fikcyjny";
    assert(!pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::opened==1 && QTextStream::created==0);
    assert(QSaveFile::committed==0 && QMessageBox::errors==1);
    assert(QSaveFile::saved=="poprzedni zapis fikcyjny");
    assert(pane.m_visibleCount==1 && pane.m_logEntries.size()==2);
    assert(terminal.text=="Fikcyjny wpis" && filter.name=="WARNING");
    QSaveFile::failOpen=false;
    assert(pane.exportLogsToFile("retry.txt"));
    assert(QSaveFile::opened==2 && QTextStream::created==1);
    assert(QSaveFile::committed==1 && QMessageBox::errors==1);
    assert(QSaveFile::saved.find("Fikcyjny wpis")!=std::string::npos);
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
