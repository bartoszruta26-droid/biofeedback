#!/usr/bin/env python3
"""Exercise the Outline CSV export decision around a synthetic dialog."""
import os
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "src/tab/OutlineTab.cpp").read_text(encoding="utf-8")
callback = src.split("connect(exportGraphButton, &QPushButton::clicked, this, [this]() {", 1)[1]
callback = callback.split("\n    });", 1)[0]
harness = r"""
#include <cassert>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

struct QString : std::string {
    using std::string::string;
    static QString number(double value, char, int) {
        char converted[32]{};
        std::snprintf(converted, sizeof(converted), "%.15g", value);
        return converted;
    }
    bool isEmpty() const { return empty(); }
    template<class T> QString arg(const T&) const { return *this; }
};
#define QStringLiteral(x) QString(x)
QString tr(const char* x) { return x; }
namespace Qt { enum { ISODateWithMs }; }
namespace gui {
struct TimeFixture { QString toString(int) const { return "fixture-time"; } };
struct DataPoint { TimeFixture timestamp; double value; };
}
struct Graph {
    std::vector<gui::DataPoint> data;
    auto dataPointCount() const { return data.size(); }
    auto getData() const { return data; }
};
struct QFileDialog {
    static inline QString result;
    static inline std::function<void()> duringDialog;
    static QString getSaveFileName(void*, const QString&, const QString&, const QString&) {
        duringDialog();
        return result;
    }
};
namespace QIODevice { enum { WriteOnly = 1, Text = 2 }; }
struct QSaveFile {
    static inline int opens = 0, commits = 0;
    static inline bool allowOpen = true, allowCommit = true;
    static inline std::string stored;
    std::string buffer;
    explicit QSaveFile(const QString&) {}
    bool open(int) { ++opens; return allowOpen; }
    bool commit() { ++commits; if (!allowCommit) return false; stored = buffer; return true; }
    QString errorString() const { return "fixture"; }
};
struct QTextStream {
    enum { Ok, WriteFailed }; QSaveFile* file;
    static inline bool allowWrite = true;
    explicit QTextStream(QSaveFile* f) : file(f) {}
    template<class T> QTextStream& operator<<(const T& v) { file->buffer += v; return *this; }
    void flush() {}
    int status() const { return allowWrite ? Ok : WriteFailed; }
};
struct QMessageBox {
    static inline int infos = 0, warnings = 0;
    static inline QString lastWarning;
    static void information(void*, const QString&, const QString&) { ++infos; }
    static void warning(void*, const QString&, const QString& message) { ++warnings; lastWarning = message; }
};
struct Window {
    Graph graph;
    Graph* m_forceGraph = &graph;
    QString m_currentPatientUuid = "synthetic-a";
    void exportCsv() {
@CALLBACK@
    }
};
int main() {
    Window window;
    for (int branch = 0; branch < 3; ++branch) {
        window.graph.data = {{{}, 2.5}};
        window.m_currentPatientUuid = "synthetic-a";
        QSaveFile::opens = QSaveFile::commits = 0;
        QSaveFile::stored.clear();
        QFileDialog::result = branch == 1 ? "" : "ignored-fixture.csv";
        QFileDialog::duringDialog = [&] {
            window.graph.data = {{{}, 9.5}};
            if (branch == 2) window.m_currentPatientUuid = "synthetic-b";
        };
        window.exportCsv();
        if (branch == 0) {
            assert(QSaveFile::opens == 1 && QSaveFile::commits == 1);
            assert(QSaveFile::stored == "timestamp_iso8601;force_n\nfixture-time;2.5\n");
        } else {
            assert(QSaveFile::opens == 0 && QSaveFile::stored.empty());
        }
    }
    // A previous file must survive every rejected transaction.
    for (int failure = 0; failure < 3; ++failure) {
        window.graph.data = {{{}, 2.5}};
        window.m_currentPatientUuid = "synthetic-a";
        QSaveFile::opens = QSaveFile::commits = 0;
        QSaveFile::stored = "previous export";
        QSaveFile::allowOpen = failure != 0;
        QTextStream::allowWrite = failure != 1;
        QSaveFile::allowCommit = failure != 2;
        QMessageBox::infos = QMessageBox::warnings = 0;
        QFileDialog::result = "ignored-fixture.csv";
        QFileDialog::duringDialog = [] {};
        window.exportCsv();
        assert(QSaveFile::opens == 1);
        assert(QSaveFile::commits == (failure == 2 ? 1 : 0));
        assert(QSaveFile::stored == "previous export");
        assert(QMessageBox::infos == 0 && QMessageBox::warnings == 1);
        const char* expected = failure == 0 ? "Nie można zapisać pliku"
            : failure == 1 ? "błąd zapisu treści CSV" : "zatwierdzić pliku docelowego";
        assert(QMessageBox::lastWarning.find(expected) != std::string::npos);
    }
}
"""
with tempfile.TemporaryDirectory(prefix="biofeedback-outline-export-") as work:
    source = Path(work) / "probe.cpp"
    binary = Path(work) / "probe"
    source.write_text(harness.replace("@CALLBACK@", callback), encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra",
                    str(source), "-o", str(binary)], check=True, timeout=30)
    subprocess.run([str(binary)], check=True, timeout=10)
print("Outline export: snapshot, cancellation, context change and three write failures passed")
