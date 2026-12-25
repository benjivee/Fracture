#pragma once
// Where the ground is and where grass can stand on it, metre by metre: read off the finished world, so nothing grows through roads and floors.
#include "physics/climate.h"
#include "physics/physics.h"

namespace fr {
constexpr glm::ivec2 kMeadow{1536, 1024};                   // points, over the same rectangle as climate::kLo and kSize
// x height of the ground, or of the bottom under water; y 0 nothing grows, 0.5 as the climate says, 1 a lawn that someone keeps
std::vector<glm::vec2> meadow(const std::vector<Object>& world);
} // namespace fr
