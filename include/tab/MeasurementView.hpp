#pragma once

#include <algorithm>

namespace tab::measurementview {

// Limit the unit-boundary scan to samples that can actually be displayed.
// The complete recording remains untouched, including older mixed units.
template<class Samples>
int visibleSuffixStart(const Samples& samples, int capacity)
{
    const int size = samples.size();
    if (size == 0 || capacity <= 0) return size;
    const int lower = std::max(0, size - capacity);
    const auto& unit = samples.at(size - 1).unit;
    int start = size - 1;
    while (start > lower && samples.at(start - 1).unit == unit)
        --start;
    return start;
}

} // namespace tab::measurementview
