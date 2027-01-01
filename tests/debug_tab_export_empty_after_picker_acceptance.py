"""Exercise the diagnostic save dialog when the view changes or is cancelled."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <string>

using Text = std::string;
struct QString : Text {
    using Text::Text;
    bool isEmpty() const { return empty(); }
};

struct DebugTab {
    int m_visibleCount = 3;
    int exports = 0;
    int notices = 0;
    int fileSelections = 0;
    bool cancel = false;
    QString tr(const char* message) { return message; }
    bool exportLogsToFile(const QString&) { ++exports; return true; }
    void onExportButtonClicked();
};

struct QFileDialog {
    static QString getSaveFileName(DebugTab* pane, const QString&, const QString&, const QString&) {
        ++pane->fileSelections;
        // A filter refresh during the modal picker hides all fictional log rows.
        pane->m_visibleCount = 0;
        return pane->cancel ? "" : "synthetic.txt";
    }
};

struct QMessageBox {
    static void information(DebugTab* pane, const QString& title, const QString& detail) {
        ++pane->notices;
        assert(title == "Eksport logów");
        assert(detail == "Nie zapisano pliku. W widoku nie ma już wpisów diagnostycznych.");
    }
};

@METHOD@

int main(int argc, char** argv) {
    assert(argc == 2);
    DebugTab pane;
    pane.cancel = Text(argv[1]) == "cancel";
    pane.onExportButtonClicked();
    assert(pane.fileSelections == 1);
    assert(pane.m_visibleCount == 0);
    assert(pane.exports == 0);
    assert(pane.notices == (pane.cancel ? 0 : 1));
}
"""


class ExportAfterPickerAcceptance(unittest.TestCase):
    def test_empty_view_and_explicit_cancel_are_not_reported_as_saved(self):
        source = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        start = source.index("void DebugTab::onExportButtonClicked()")
        end = source.index("\nvoid DebugTab::", start + 1)
        with tempfile.TemporaryDirectory(prefix="biofeedback-empty-export-") as directory:
            path = Path(directory) / "probe.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@METHOD@", source[start:end]), encoding="utf-8")
            subprocess.run(
                [os.environ.get("CXX", "c++"), "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(path), "-o", str(binary)], check=True, timeout=30,
            )
            for action in ("choose", "cancel"):
                with self.subTest(action=action):
                    subprocess.run([binary, action], check=True, cwd=directory, timeout=5)


if __name__ == "__main__":
    unittest.main()
