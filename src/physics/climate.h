#pragma once
// What the ground and the air are like, everywhere on the map. The regions flow into each other through it: the shader paints the ground
// with it, the weather asks it what falls from the sky, and the haze takes its colour from it.
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace fr::climate {
struct Place { float sand = 0, snow = 0, grass = 0, path = 0; };     // each 0 to 1. They lie on top of each other in this order: grass, path, sand, snow
Place at(glm::vec2 p);
float dust(glm::vec3 at);                                    // how much desert there is in the air
float cold(glm::vec3 at);                                    // how much of what falls is snow

// The same as a picture for the graphics chip, four bytes a point, from the north-west corner.
constexpr glm::vec2 kLo{-520, -640}, kSize{1536, 1024};
constexpr glm::ivec2 kPoints{512, 341};
std::vector<uint8_t> picture();

// Tracks across the open country, from region to region.
struct Track { std::vector<glm::vec2> points; };
const std::vector<Track>& tracks();
} // namespace fr::climate
