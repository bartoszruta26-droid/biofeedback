#pragma once
#include <algorithm>
namespace games {
// Zero denotes an unassigned identity (e.g. a synthetic fixture).
template<class Container, class Entity>
auto previousEntity(const Container& previous, const Entity& current) {
    return std::find_if(previous.cbegin(), previous.cend(), [&](const auto& item) {
        return current.renderId != 0 && current.renderId == item.renderId;
    });
}
} // namespace games
