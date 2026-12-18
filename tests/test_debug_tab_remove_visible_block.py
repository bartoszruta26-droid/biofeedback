"""Check removal of a visible diagnostics block with a synthetic document."""
import os
from pathlib import Path
import subprocess
import tempfile
import unittest


class DebugVisibleBlockRemoval(unittest.TestCase):
    def test_front_removal_preserves_later_blocks_and_clears_only_the_last(self):
        src = (Path(__file__).resolve().parents[1] / "src/tab/DebugTab.cpp").read_text(
            encoding="utf-8")
        start = src.index("void DebugTab::removeFirstVisibleEntry()")
        production = src[start:src.index("\n}", start) + 2]
        fixture = r'''
#include <cassert>
#include <string>
#include <vector>

using Blocks = std::vector<std::string>;
struct Terminal {
    Blocks rows{"Próba A", "Próba B", "Próba C"};
    int clears = 0;
    void clear() { rows.clear(); ++clears; }
    Blocks* document() { return &rows; }
};
struct QTextCursor {
    enum Op { Start, NextBlock };
    enum Anchor { MoveAnchor, KeepAnchor };
    Blocks* rows;
    bool atStart = false, selected = false;
    explicit QTextCursor(Blocks* value) : rows(value) {}
    void movePosition(Op op, Anchor anchor = MoveAnchor) {
        if (op == Start) { assert(anchor == MoveAnchor); atStart = true; }
        else { assert(atStart && anchor == KeepAnchor); selected = true; }
    }
    void removeSelectedText() {
        assert(selected && rows->size() > 1);
        rows->erase(rows->begin());
    }
};
struct DebugTab {
    Terminal* m_debugTerminal;
    int m_visibleCount = 3;
    void removeFirstVisibleEntry();
};
''' + production + r'''
int main() {
    Terminal terminal;
    DebugTab tab{&terminal};
    tab.removeFirstVisibleEntry();
    assert((terminal.rows == Blocks{"Próba B", "Próba C"}));
    assert(tab.m_visibleCount == 2 && terminal.clears == 0);
    tab.removeFirstVisibleEntry();
    assert((terminal.rows == Blocks{"Próba C"}));
    assert(tab.m_visibleCount == 1 && terminal.clears == 0);
    tab.removeFirstVisibleEntry();
    assert(terminal.rows.empty() && tab.m_visibleCount == 0 && terminal.clears == 1);
    tab.removeFirstVisibleEntry();
    assert(terminal.rows.empty() && tab.m_visibleCount == 0);
}
'''
        with tempfile.TemporaryDirectory() as work:
            unit = Path(work) / "fixture.cpp"
            binary = unit.with_suffix("")
            unit.write_text(fixture, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall",
                            "-Wextra", "-Werror", str(unit), "-o", str(binary)],
                           check=True, timeout=30)
            subprocess.run([str(binary)], check=True, timeout=5)


if __name__ == "__main__":
    unittest.main()
