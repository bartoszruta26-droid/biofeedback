"""Verify the time-label drawing loop in isolation, without a display or Qt."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory
import unittest


class TimeLabels(unittest.TestCase):
    def test_only_visible_labels_are_formatted_without_changing_values(self):
        src = (Path(__file__).resolve().parents[1] / "src/gui/GraphWidget.cpp").read_text()
        start = src.index("        int timeSteps = 6;")
        stop = src.index("\n\n    } catch", start)
        code = r'''
#include <algorithm>
#include <cassert>
#include <iostream>
#include <vector>
using qint64 = long long;
struct Rect {
 double l,t,w,h; Rect(double a,double b,double c,double d):l(a),t(b),w(c),h(d){}
 double left() const{return l;} double right() const{return l+w;}
 double bottom() const{return t+h;} double width() const{return w;}
};
using QRectF=Rect;
#define QStringLiteral(x) x
namespace Qt {const int AlignCenter=0;}
using QString=long long;
int formats=0;
struct QDateTime {
 qint64 offset=0;
 QDateTime addSecs(qint64 s) const {return {offset+s};}
 QDateTime time() const{return *this;}
 QString toString(const char*) const{++formats;return offset;}
};
double qBound(double l,double x,double h){return std::clamp(x,l,h);}
struct Metrics{double horizontalAdvance(const char*)const{return 48;}};
struct Painter{
 std::vector<qint64> labels;
 Metrics fontMetrics()const{return {};}
 void drawText(QRectF,int,QString s){labels.push_back(s);}
};
void draw(Painter& painter, int w, QRectF area) {
 const QDateTime m_renderNow{};
 const int m_timeRangeSeconds=60;
 auto width=[&]{return w;};
''' + src[start:stop] + r'''
}
int main(){
 auto check=[](int width, QRectF rect, std::vector<qint64> expect){
  Painter p;formats=0;draw(p,width,rect);
  assert(p.labels==expect);
  std::cout << width << ": " << formats << " formats for " << p.labels.size() << " labels" << std::endl;
  assert(formats==static_cast<int>(expect.size()));
 };
 check(40,{5,0,20,10},{});
 check(100,{40,0,50,10},{-60});
 check(250,{40,0,195,10},{-60,-40,0});
 check(600,{40,0,500,10},{-60,-50,-40,-30,-20,-10,0});
}
'''
        with TemporaryDirectory() as work:
            source = Path(work) / "fixture.cpp"
            binary = Path(work) / "fixture"
            source.write_text(code, encoding="utf-8")
            subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-Wall",
                            "-Wextra", "-Werror", str(source), "-o", str(binary)], check=True)
            subprocess.run([str(binary)], check=True)
