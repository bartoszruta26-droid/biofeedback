"""Run the diagnostic filter callback with synthetic state and no Qt widget."""
from pathlib import Path
import re
import subprocess
import tempfile
import unittest

SOURCE = Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp"


class EquivalentQuery(unittest.TestCase):
    def test_only_changed_trimmed_queries_rebuild_the_diagnostic_view(self):
        source = SOURCE.read_text(encoding="utf-8")
        match = re.search(
            r"connect\(textFilter, &QLineEdit::textChanged, this, \[this\]\(const QString& text\) \{(.*?)\n    \}\);",
            source, re.S,
        )
        self.assertIsNotNone(match)
        harness = r'''
#include <cassert>
#include <mutex>
#include <string>
struct QString {
    std::string value;
    QString trimmed() const {
        const auto first = value.find_first_not_of(" \t");
        if (first == std::string::npos) return {""};
        return {value.substr(first, value.find_last_not_of(" \t") - first + 1)};
    }
    bool operator==(const QString& other) const { return value == other.value; }
};
struct Fixture {
    QString m_messageFilter{""};
    std::mutex m_messageMutex;
    int rebuilds = 0;
    void rebuildFilteredView() { ++rebuilds; }
    void change(const QString& text) {
''' + match.group(1) + r'''
    }
};
int main() {
    Fixture f;
    f.change({" \t "});
    assert(f.rebuilds == 0);
    f.change({"alpha beta"});
    assert(f.rebuilds == 1);
    f.change({"  alpha beta\t"});
    assert(f.rebuilds == 1);
    f.change({"alpha  beta"});
    assert(f.rebuilds == 2 && f.m_messageFilter.value == "alpha  beta");
    f.change({""});
    f.change({" \t"});
    assert(f.rebuilds == 3 && f.m_messageFilter.value.empty());
}
'''
        with tempfile.TemporaryDirectory() as directory:
            src = Path(directory) / "fixture.cpp"
            app = Path(directory) / "fixture"
            src.write_text(harness, encoding="utf-8")
            subprocess.run(
                ["c++", "-std=c++17", "-Wall", "-Wextra", "-Werror", "-pthread",
                 str(src), "-o", str(app)], check=True, timeout=20,
            )
            subprocess.run([str(app)], cwd=directory, check=True, timeout=5)
