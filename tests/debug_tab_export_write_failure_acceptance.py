"""Check export reporting with synthetic writer failures and no filesystem writes."""
from pathlib import Path
import os
import subprocess
import tempfile
import unittest


class DiagnosticExportWriteFailure(unittest.TestCase):
    def test_failed_stream_or_commit_never_reports_success(self):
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
    static inline bool failCommit=false;
    static inline std::string saved;
    std::ostringstream contents;
    explicit QSaveFile(const QString&) {}
    bool open(int) { return true; }
    QString errorString() { return ""; }
    bool commit() { ++committed; if(failCommit) return false; saved=contents.str(); return true; }
};
struct QTextStream {
    enum { Ok, Failed }; QSaveFile* file;
    static inline bool fail=false;
    explicit QTextStream(QSaveFile* f) : file(f) {}
    template<class T> QTextStream& operator<<(const T& value) { file->contents << value; return *this; }
    void flush() {}
    int status() { return fail ? Failed : Ok; }
};
struct QMessageBox {
    static inline int errors=0;
    static void critical(void*, const QString&, const QString& message) {
        assert(message.find("Nie udało się zapisać logów")!=std::string::npos); ++errors;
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
    QTextStream::fail=true;
    assert(!pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::committed==0 && QMessageBox::errors==1);
    QTextStream::fail=false; QSaveFile::failCommit=true;
    assert(!pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::committed==1 && QMessageBox::errors==2);
    assert(QSaveFile::saved=="poprzedni zapis fikcyjny");
    QSaveFile::failCommit=false;
    assert(pane.exportLogsToFile("fictional.txt"));
    assert(QSaveFile::committed==2 && QMessageBox::errors==2);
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
