#!/usr/bin/env python3
"""Exercise the actual graph-axis method with a recording painter."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
MOCK = r"""
#include <cassert>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <vector>

struct QRectF {
    double l, t, r, b;
    double left() const { return l; }
    double top() const { return t; }
    double right() const { return r; }
    double bottom() const { return b; }
};
struct QLine {
    int a, b, c, d;
    QLine(int a, int b, int c, int d) : a(a), b(b), c(c), d(d) {}
    bool operator==(const QLine& o) const {
        return a == o.a && b == o.b && c == o.c && d == o.d;
    }
};
struct QPen {
    int color, width;
    QPen(int c, int w) : color(c), width(w) {}
};
struct QPainter {
    int writes = 0, pens = 0, color = 0, width = 0;
    std::vector<QLine> lines;
    void setPen(const QPen& p) { ++pens; color = p.color; width = p.width; }
    void drawLine(int a, int b, int c, int d) {
        ++writes;
        lines.emplace_back(a,b,c,d);
    }
    void drawLines(const QLine* start,int count) {
        ++writes;
        lines.insert(lines.end(),start,start+count);
    }
};
struct GraphWidget {
    QRectF area;
    int m_textColor;
    QRectF plotArea() const { return area; }
    void drawAxes(QPainter&);
};
"""
DRIVER = r"""
int main() {
    for (int mode : {0, 1}) {
        int measured = 0;
        for (int attempt = 0; attempt < 19; ++attempt) {
            int calls = 0;
            for (int i = 0; i < 120; ++i) {
                const QRectF area{12.75,16.75,mode ? 45.25 + i : 900.25,92.75 + i};
                GraphWidget graph{area,0x114400+i};
                QPainter painter;
                graph.drawAxes(painter);
                const std::vector<QLine> want{
                    {12,92+i,mode ? 45+i : 900,92+i},
                    {12,16,12,92+i},
                };
                assert(painter.lines == want);
                assert(painter.pens == 1 && painter.color == graph.m_textColor && painter.width == 2);
                calls += painter.writes;
            }
            if (attempt >= 4) {
                measured++;
                if (calls != @EXPECTED_CALLS@) {
                    std::cerr << "axis draw calls per 120 frames: " << calls << '\n';
                    return 11;
                }
            }
        }
        assert(measured == 15);
    }
}
"""


@unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
class GraphAxesBatchTests(unittest.TestCase):
    def test_axis_geometry_pen_and_order_are_preserved_with_one_draw_call(self):
        text = (ROOT / "src/gui/GraphWidget.cpp").read_text(encoding="utf-8")
        start = text.index("void GraphWidget::drawAxes(")
        end = text.index("\nnamespace {", start)
        with TemporaryDirectory() as work:
            folder = Path(work)
            driver = folder / "axes.cpp"
            output = folder / "axes"
            driver.write_text(MOCK + text[start:end] + DRIVER.replace("@EXPECTED_CALLS@", "120"),
                              encoding="utf-8")
            built = subprocess.run(["c++", "-std=c++17", "-Wall", "-Wextra", str(driver),
                                    "-o", str(output)], cwd=folder, capture_output=True,
                                   text=True, timeout=30)
            self.assertEqual(0, built.returncode, built.stderr)
            ran = subprocess.run([str(output)], cwd=folder, capture_output=True, text=True, timeout=10)
            self.assertEqual(0, ran.returncode, ran.stderr)


if __name__ == "__main__":
    unittest.main()
