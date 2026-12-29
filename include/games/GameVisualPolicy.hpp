#pragma once

namespace games::visual {
// Millidegrees Celsius. Invalid or missing samples disable adaptation.
inline int qualityLevel(int previous, int temp, bool enabled)
{
    if (!enabled || temp < 0 || temp > 125000) return 0;
    if (temp >= 80000 || (previous == 2 && temp >= 75000)) return 2;
    if (temp >= 75000 || (previous >= 1 && temp >= 70000)) return 1;
    return 0;
}

inline int effectiveFps(int manual, int level)
{
    if (!level) return manual;
    const int cap = level == 2 ? 30 : 60;
    return manual > 0 && manual < cap ? manual : cap;
}

// Adjust only after a sustained window; never change simulation timing.
inline int drawLevel(int previous, long long meanNs)
{
    if (meanNs >= 24000000 || (previous == 2 && meanNs >= 16000000)) return 2;
    if (meanNs >= 13000000 || (previous >= 1 && meanNs >= 9000000)) return 1;
    return 0;
}

struct Coordinates { double x, y; };

inline Coordinates interpolate(double x, double y, double nextX, double nextY,
                               double alpha, bool vectorize)
{
#if defined(__GNUC__) || defined(__clang__)
    if (vectorize) {
        using Pair = double __attribute__((vector_size(16)));
        const Pair start{x, y};
        const Pair result = start + (Pair{nextX, nextY} - start) * Pair{alpha, alpha};
        return {result[0], result[1]};
    }
#else
    (void)vectorize;
#endif
    return {x + (nextX - x) * alpha, y + (nextY - y) * alpha};
}

inline void mapWave(double* values, int n, double center, double scale, bool vectorize)
{
    int i = 0;
#if defined(__GNUC__) || defined(__clang__)
    if (vectorize) {
        using Pair = double __attribute__((vector_size(16)));
        for (; i + 1 < n; i += 2) {
            const Pair v{values[i], values[i + 1]};
            const Pair y = Pair{center, center} + v * Pair{scale, scale};
            values[i] = y[0];
            values[i + 1] = y[1];
        }
    }
#else
    (void)vectorize;
#endif
    for (; i < n; ++i) values[i] = center + values[i] * scale;
}

// AArch64 GCC/Clang lower these two double lanes to Advanced SIMD.
// Keep wrapping scalar to preserve fmod semantics.
inline void starPositions(double* out, int count, double offset, bool vectorize)
{
    int i = 0;
#if defined(__GNUC__) || defined(__clang__)
    if (vectorize) {
        using Pair = double __attribute__((vector_size(16)));
        for (; i + 1 < count; i += 2) {
            const Pair origin{53.0 * i, 53.0 * (i + 1)};
            const Pair speed{0.55 + (i % 4) * 0.45, 0.55 + ((i + 1) % 4) * 0.45};
            const Pair y = origin + Pair{offset, offset} * speed;
            out[i] = y[0];
            out[i + 1] = y[1];
        }
    }
#else
    (void)vectorize;
#endif
    for (; i < count; ++i)
        out[i] = i * 53.0 + offset * (0.55 + (i % 4) * 0.45);
}
}
