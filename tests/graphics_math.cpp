#include "trig.hpp"
#include <cmath>
#include <iostream>
#include <limits>

namespace M = neptune::graphics_math;

bool check(float x) {
    const auto sine = M::sine(x), cosine = M::cosine(x);
    const auto angle = static_cast<double>(x);
    if (std::abs(sine - std::sin(angle)) <= 2e-6 &&
        std::abs(cosine - std::cos(angle)) <= 2e-6) return true;
    std::cerr << "Unexpected trigonometric result for " << x << ": " << sine << ", " << cosine << '\n';
    return false;
}

int main() {
    if (!std::signbit(M::sine(-0.0f)) || std::signbit(M::sine(0.0f)) || M::cosine(0.0f) != 1) return 1;
    using Limits = std::numeric_limits<float>;
    for (float x : {0.0f, Limits::min(), 1.5707963f, 3.1415927f, 10000.0f,
                    std::nextafter(10000.0f, Limits::infinity()), 1e10f, 1e30f, Limits::max()}) {
        if (!check(x) || !check(-x)) return 2;
    }
    for (int i = -4096; i <= 4096; ++i) {
        if (!check(i * 2.7182817f)) return 3;
    }
    for (float x : {Limits::infinity(), -Limits::infinity(), Limits::quiet_NaN()}) {
        if (!std::isnan(M::sine(x)) || !std::isnan(M::cosine(x))) return 4;
    }
}
