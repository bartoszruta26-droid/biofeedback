#include "games/GameVisualPolicy.hpp"
#include <cassert>
#include <cmath>

int main()
{
    using namespace games::visual;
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
