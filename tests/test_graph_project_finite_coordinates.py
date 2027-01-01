#!/usr/bin/env python3
"""Compare exact projected coordinates with a synthetic geometry fixture."""
from pathlib import Path
import shutil
import subprocess
from tempfile import TemporaryDirectory
import unittest

ROOT = Path(__file__).resolve().parents[1]
PREAMBLE = r"""
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
using qint64 = std::int64_t;
struct QPointF {
    double x, y;
    QPointF(double x, double y) : x(x), y(y) {}
};
struct QDateTime {
    qint64 ms;
    qint64 toMSecsSinceEpoch() const { return ms; }
};
struct QRectF {
    double x, y, w, h;
    double left() const { return x; }
    double width() const { return w; }
    double bottom() const { return y + h; }
    double height() const { return h; }
};
template<class T>
const T& qBound(const T& low, const T& value, const T& high) {
    return value < low ? low : high < value ? high : value;
}
"""
DRIVER = r"""
int main() {
    constexpr qint64 now = 1700000000000;
    constexpr qint64 range = 5000;
    constexpr double low = -150, high = 200, span = high - low;
    const QRectF usual{12, 24, 800, 280};
    const double inf = std::numeric_limits<double>::infinity();
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double huge = std::numeric_limits<double>::max();

    const auto middle = projectGraphPoint({now - range / 2}, 25, usual, now, range, low, high, span);
    assert(middle.x == 412 && middle.y == 164);
    const auto earlier = projectGraphPoint({now - range - 1}, -huge, usual, now, range, low, high, span);
    assert(earlier.x == 12 && earlier.y == 304);
    const auto later = projectGraphPoint({now + 1}, huge, usual, now, range, low, high, span);
    assert(later.x == 812 && later.y == 24);
    for (const QRectF bad : {QRectF{12, 24, inf, 280}, QRectF{12, 24, nan, 280},
                             QRectF{12, 24, 800, inf}, QRectF{12, 24, 800, nan}}) {
        const auto point = projectGraphPoint({now - range / 2}, 25, bad, now, range, low, high, span);
        assert(point.x == 0 && point.y == 0);
    }
}
"""


@unittest.skipUnless(shutil.which("c++"), "Requires a C++17 compiler")
class GraphProjectionTests(unittest.TestCase):
    def test_projected_and_fallback_coordinates(self):
        source = (ROOT / "src/gui/GraphWidget.cpp").read_text(encoding="utf-8")
        start = source.index("QPointF projectGraphPoint(")
        end = source.index("} // namespace", start)
        with TemporaryDirectory() as work:
            folder = Path(work)
            driver = folder / "projection.cpp"
            exe = folder / "projection"
            driver.write_text("#include <initializer_list>\n" + PREAMBLE +
                              source[start:end] + DRIVER, encoding="utf-8")
            built = subprocess.run(["c++", "-O3", "-std=c++17", str(driver), "-o", str(exe)],
                                   cwd=folder, capture_output=True, text=True, timeout=30)
            self.assertEqual(0, built.returncode, built.stderr)
            ran = subprocess.run([str(exe)], cwd=folder, capture_output=True, text=True, timeout=10)
            self.assertEqual(0, ran.returncode, ran.stderr)


if __name__ == "__main__":
    unittest.main()
