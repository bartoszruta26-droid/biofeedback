"""Exercise the actual bucket selection and emission code with projected fixtures.

This isolated C++17 test does not require Qt or exercise real rendering.
Run: python3 tests/graph_pixel_bucket_acceptance.py
"""
from pathlib import Path
import os
import subprocess
import tempfile

source = (Path(__file__).resolve().parents[1] / "src/gui/GraphWidget.cpp").read_text(encoding="utf-8")

def section(start, end):
    begin = source.index(start)
    return source[begin:source.index(end, begin)]

bucket = section("    struct PixelBucket {", "    // Min/max envelope")
select = section("        if (!std::isfinite(point.x()) || !std::isfinite(point.y())) {", "    QPainterPath path;")
emit = section("    QPainterPath path;", "    if (!started) {\n        return;")
fixture = r'''
#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>
#include <vector>
struct QPointF {
    double a{}, b{};
    double x() const { return a; }
    double y() const { return b; }
    bool operator==(const QPointF& other) const { return a == other.a && b == other.b; }
};
struct QPainterPath {
    std::vector<QPointF> vertices;
    void moveTo(QPointF p) { vertices.push_back(p); }
    void lineTo(QPointF p) { vertices.push_back(p); }
};
struct Area { double left() const { return 0; } };
int qBound(int low, int value, int high) { return std::clamp(value, low, high); }
std::vector<QPointF> actual(const std::vector<QPointF>& points, int bucketCount) {
    Area area;
BUCKET
    std::vector<PixelBucket> buckets(bucketCount);
    for (int i = 0; i < static_cast<int>(points.size()); ++i) {
        const auto point = points[i];
SELECT
EMIT
    return path.vertices;
}
std::vector<QPointF> expected(const std::vector<QPointF>& points, int count) {
    std::vector<QPointF> result;
    for (int column = 0; column < count; ++column) {
        std::vector<QPointF> members;
        for (auto p : points) {
            if (!std::isfinite(p.x()) || !std::isfinite(p.y())) continue;
            if (std::clamp(static_cast<int>(p.x()), 0, count - 1) == column)
                members.push_back(p);
        }
        if (members.empty()) continue;
        auto less = [](auto a, auto b) { return a.y() < b.y(); };
        auto lo = std::min_element(members.begin(), members.end(), less);
        auto hi = std::max_element(members.begin(), members.end(), less);
        result.push_back(*(lo < hi ? lo : hi));
        if (lo != hi) result.push_back(*(lo < hi ? hi : lo));
    }
    return result;
}
int main() {
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const std::vector<std::vector<QPointF>> cases = {
        {}, {{nan, 1}}, {{0, 0}}, {{0, 1}, {0, 1}},
        {{0, 5}, {0, -4}, {0, 9}}, {{0, 9}, {0, -4}, {0, 5}},
        {{0, 2}, {0.5, 2}, {0.7, 1}}, {{0, 2}, {3, 5}},
        {{-2, 1}, {8, 2}}, {{0, nan}, {0, 1}, {3, 2}}
    };
    for (int columns : {1, 4, 17})
        for (const auto& points : cases)
            assert(actual(points, columns) == expected(points, columns));
}
'''.replace("BUCKET", bucket).replace("SELECT", select).replace("EMIT", emit)
with tempfile.TemporaryDirectory(prefix="graph-buckets-") as temp:
    work = Path(temp)
    cpp, binary = work / "test.cpp", work / "test"
    cpp.write_text(fixture, encoding="utf-8")
    subprocess.run([os.environ.get("CXX", "c++"), "-std=c++17", "-fsanitize=undefined", "-fno-sanitize-recover=all", str(cpp), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True)
print("30 projected bucket cases passed (isolated C++17 / UBSan).")
