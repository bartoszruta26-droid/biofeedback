"""Exercise the diagnostic text-change handler with synthetic input only."""
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HARNESS = r"""
#include <cassert>
#include <mutex>
#include <string>

struct QString : std::string {
    using std::string::string;
    QString trimmed() const {
        auto first = find_first_not_of(" \t\r\n");
        if (first == npos) return {};
        auto last = find_last_not_of(" \t\r\n");
        return QString(substr(first, last - first + 1).c_str());
    }
};

struct Diagnostic {
    QString m_messageFilter;
    std::mutex m_messageMutex;
    int rebuilds = 0;
    void rebuildFilteredView() { ++rebuilds; }
    void input(const QString& text) {
@HANDLER@
    }
};

int main() {
    Diagnostic tab;
    tab.input(" \t ");
    assert(tab.m_messageFilter.empty() && tab.rebuilds == 0);
    tab.input("  alpha  beta ");
    assert(tab.m_messageFilter == "alpha  beta" && tab.rebuilds == 1);
    tab.input("\talpha  beta\r\n");
    assert(tab.m_messageFilter == "alpha  beta" && tab.rebuilds == 1);
    tab.input("alpha beta");
    assert(tab.m_messageFilter == "alpha beta" && tab.rebuilds == 2);
    tab.input("");
    assert(tab.m_messageFilter.empty() && tab.rebuilds == 3);
    tab.input(" ");
    assert(tab.m_messageFilter.empty() && tab.rebuilds == 3);
}
"""


class DiagnosticTextChangeTest(unittest.TestCase):
    def test_equivalent_input_does_not_rebuild_but_inner_spaces_remain_significant(self):
        src = (ROOT / "src/tab/DebugTab.cpp").read_text(encoding="utf-8")
        signal = "&QLineEdit::textChanged"
        self.assertEqual(src.count(signal), 1)
        start = src.index("{", src.index(signal)) + 1
        end = src.index("\n    });", start)
        handler = src[start:end]
        with TemporaryDirectory() as tmp:
            path = Path(tmp) / "filter.cpp"
            binary = path.with_suffix("")
            path.write_text(HARNESS.replace("@HANDLER@", handler), encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                 str(path), "-o", str(binary)], check=True, timeout=30
            )
            subprocess.run([binary], check=True, cwd=tmp, timeout=5)


if __name__ == "__main__":
    unittest.main()
