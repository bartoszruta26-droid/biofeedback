#include "games/GameVisualPolicy.hpp"
#include <cassert>
#include <cmath>

int main()
{
    using namespace games::visual;
    for (int i = 0; i <= 4096; ++i) {
        const double alpha = i / 4096.0;
        const auto plain = interpolate(-0.2 * i, 73.5, 147.1, -22.7 * i, alpha, false);
        const auto simd = interpolate(-0.2 * i, 73.5, 147.1, -22.7 * i, alpha, true);
        assert(std::abs(plain.x - simd.x) < 1e-10);
        assert(std::abs(plain.y - simd.y) < 1e-10);
    }
    assert(qualityLevel(0, 74999, true) == 0);
    assert(qualityLevel(0, 75000, true) == 1);
    assert(qualityLevel(1, 80000, true) == 2);
    assert(qualityLevel(2, 75000, true) == 2);
    assert(qualityLevel(2, 74999, true) == 1);
    assert(qualityLevel(1, 70000, true) == 1);
    assert(qualityLevel(1, 69999, true) == 0);
    assert(qualityLevel(2, -1, true) == 0);
    assert(qualityLevel(0, 90000, false) == 0);
    assert(effectiveFps(0, 0) == 0 && effectiveFps(0, 1) == 60);
    assert(effectiveFps(30, 1) == 30 && effectiveFps(120, 2) == 30);
    assert(drawLevel(0, 13000000) == 1 && drawLevel(1, 24000000) == 2);
    assert(drawLevel(2, 16000000) == 2 && drawLevel(2, 15999999) == 1);
    assert(drawLevel(1, 9000000) == 1 && drawLevel(1, 8999999) == 0);
    for (int n = 0; n <= 4097; ++n) {
        double wave[4098];
        for (int i = 0; i <= n; ++i) wave[i] = (i - 2048) / 2048.0;
        const double sentinel = wave[n];
        const double scale = n % 2 ? -410.4 : 345.6;
        mapWave(wave, n, 540, scale, true);
        for (int i = 0; i < n; ++i)
            assert(std::abs(wave[i] - (540 + (i - 2048) / 2048.0 * scale)) < 1e-10);
        assert(wave[n] == sentinel);
    }
    for (int n = 0; n <= 46; ++n) {
        for (int k = 0; k < 1000; ++k) {
            double reference[47]{}, result[47]{};
            starPositions(reference, n, k * 1.125, false);
            starPositions(result, n, k * 1.125, true);
            for (int i = 0; i < n; ++i)
                assert(std::abs(reference[i] - result[i]) < 1e-10);
            assert(result[n] == 0);
        }
    }
}
