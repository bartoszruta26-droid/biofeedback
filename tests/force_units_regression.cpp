#include "measurement/Units.hpp"

#include <cmath>
#include <iostream>
#include <limits>

int main() {
    using biofeedback::measurement::gramsToNewtons;
    using biofeedback::measurement::newtonsToKilogramForce;
    const auto near = [](double actual, double expected) {
        return std::abs(actual - expected) < 1e-9;
    };
    if (!near(gramsToNewtons(0.0), 0.0) ||
        !near(gramsToNewtons(1000.0), 9.80665) ||
        !near(gramsToNewtons(100.0), 0.980665) ||
        !near(gramsToNewtons(-100.0), -0.980665) ||
        !near(std::abs(gramsToNewtons(-100.0)), 0.980665) ||
        !near(newtonsToKilogramForce(9.80665), 1.0) ||
        !near(newtonsToKilogramForce(0.980665), 0.1)) {
        std::cerr << "SI force conversion regression failed\n";
        return 1;
    }
    // Even the largest finite mass input has a representable SI result.
    const double limit = std::numeric_limits<double>::max();
    const double expected = (limit / 1000.0) * 9.80665;
    for (double sign : {-1.0, 1.0}) {
        const double actual = gramsToNewtons(sign * limit);
        if (!std::isfinite(actual) || std::abs(actual / (sign * expected) - 1.0) > 1e-14) {
            std::cerr << "Finite mass conversion overflow or sign regression\n";
            return 1;
        }
    }
    // The conversion preserves signed zero and must not prematurely round
    // representable subnormal force values to zero.
    if (!std::signbit(gramsToNewtons(-0.0)) || std::signbit(gramsToNewtons(0.0)) ||
        !std::signbit(newtonsToKilogramForce(-0.0)) || std::signbit(newtonsToKilogramForce(0.0))) {
        std::cerr << "Signed zero force conversion regression\n";
        return 1;
    }
    if (std::numeric_limits<double>::has_denorm == std::denorm_present) {
        const double tiny = std::numeric_limits<double>::min() / 4.0;
        const double expected = static_cast<double>(static_cast<long double>(tiny) * 0.00980665L);
        const double tolerance = 2.0 * std::numeric_limits<double>::denorm_min();
        for (double sign : {-1.0, 1.0}) {
            const double actual = gramsToNewtons(sign * tiny);
            if (actual == 0.0 || std::abs(actual - sign * expected) > tolerance) {
                std::cerr << "Subnormal force conversion regression\n";
                return 1;
            }
        }
    }
    std::cout << "SI force conversion regression passed\n";
    return 0;
}
