#!/usr/bin/env python3
"""Check painter calls from the real point-rendering routine without Qt widgets."""

from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
HEADER = r"""
#include <algorithm>
#include <array>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <exception>
#include <iostream>
#include <limits>
#include <vector>
struct QPointF { double a,b; double x()const{return a;} double y()const{return b;} };
struct QColor { int value; QColor(int v=0):value(v){} QColor(int r,int g,int b):value(r*65536+g*256+b){} };
namespace Qt{constexpr int NoPen=0;}
struct QPainter{
 int brush=0,pen=1,count=0;
 std::array<QPointF,2> dots{}; std::array<int,2> radii{},colors{};
 void setBrush(QColor c){brush=c.value;}
 void setPen(int p){pen=p;}
 void drawEllipse(QPointF p,int x,int){dots[count]=p;radii[count]=x;colors[count++]=brush;}
 bool operator==(const QPainter& b)const{
  if(brush!=b.brush||pen!=b.pen||count!=b.count)return false;
  for(int i=0;i<count;++i)if(dots[i].a!=b.dots[i].a||dots[i].b!=b.dots[i].b||radii[i]!=b.radii[i]||colors[i]!=b.colors[i])return false;
  return true;
 }
};
struct GraphWidget {
 struct List { bool empty; bool isEmpty()const{return empty;} } m_dataPoints{};
 QColor m_lineColor{0xABC123}; bool m_isHovering=false; QPointF m_hoveredPoint{};
 QPointF dataToScreen(const QPointF& p)const{return p;}
 void drawDataPoints(QPainter&,const QPointF&);
};
"""
DRIVER = r"""

int main() {
    GraphWidget widget;
    const QPointF latest{11, 12};
    QPainter painter;
    widget.m_dataPoints.empty=true;
    widget.drawDataPoints(painter,latest);
    assert(painter.count==0 && painter.pen==1);
    widget.m_dataPoints.empty=false;
    widget.drawDataPoints(painter,latest);
    assert(painter.count==1 && painter.dots[0].a==11 && painter.dots[0].b==12);
    assert(painter.radii[0]==4 && painter.colors[0]==0xABC123 && painter.pen==0);

    const double inf=std::numeric_limits<double>::infinity();
    const double nan=std::numeric_limits<double>::quiet_NaN();
    widget.m_isHovering=true;
    for(const double invalid : {inf,-inf,nan}) {
        painter=QPainter{};
        widget.m_hoveredPoint={13,14};
        widget.drawDataPoints(painter,{invalid,2});
        assert(painter.count==1 && painter.dots[0].a==13 && painter.dots[0].b==14);
        assert(painter.radii[0]==6 && painter.colors[0]==QColor(255,100,100).value);

        painter=QPainter{};
        widget.m_hoveredPoint={13,invalid};
        widget.drawDataPoints(painter,latest);
        assert(painter.count==1 && painter.dots[0].a==11 && painter.dots[0].b==12);
    }

    painter=QPainter{};
    widget.m_hoveredPoint={13,14};
    widget.drawDataPoints(painter,latest);
    assert(painter.count==2 && painter.radii[0]==4 && painter.radii[1]==6);
}
"""


class GraphLastHoverPointRenderingTest(unittest.TestCase):
    @unittest.skipUnless(shutil.which("c++"), "Requires C++17")
    def test_keeps_point_order_and_ignores_non_finite_coordinates(self):
        source = (ROOT / "src/gui/GraphWidget.cpp").read_text(encoding="utf-8")
        start = source.index("void GraphWidget::drawDataPoints(")
        end = source.index("void GraphWidget::drawLabels", start)
        with TemporaryDirectory() as work:
            folder = Path(work)
            fixture = folder / "draft.cpp"
            fixture.write_text(HEADER + source[start:end] + DRIVER, encoding="utf-8")
            program = folder / "point-render"
            build = subprocess.run(
                ["c++", "-std=c++17", str(fixture), "-o", str(program)],
                capture_output=True, text=True, timeout=30
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            trial = subprocess.run(
                [str(program)], cwd=folder, capture_output=True, text=True, timeout=5
            )
            self.assertEqual(trial.returncode, 0, trial.stderr)
