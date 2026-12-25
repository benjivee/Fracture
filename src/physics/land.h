#pragma once
// The hills: Frost Peak in the east and Red Canyon in the west. Heights on a regular grid with two triangles in every square; the physics,
// the pictures, the snow and the water all use the same ones. Everything else in the world stands on flat ground at height 0, or on the open country between the regions.
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace fr::land {
enum Which : int { Peak, Canyon, Drift, Steppe, Coast, Foot, Count };        // Drift: the snow that lies on Frost Peak, which changes
constexpr int kHills[] = {Peak, Canyon, Steppe, Coast, Foot};                // the ones that never change
struct Grid {
    glm::vec2 lo{0};
    float step = 1;                                          // metres between two points
    int w = 0, h = 0;                                        // points along x and z
    std::vector<float> y;
    std::vector<uint8_t> skip;                               // squares without ground
    float at(int i, int j) const { return y[static_cast<size_t>(j * w + i)]; }
    float height(glm::vec2 p) const;                         // on the triangles
    bool inside(glm::vec2 p) const { return p.x >= lo.x && p.y >= lo.y && p.x <= lo.x + step * static_cast<float>(w - 1) && p.y <= lo.y + step * static_cast<float>(h - 1); }
    // The corners of all triangles, three by three, seen from above in the order the physics wants.
    std::vector<glm::vec3> triangles() const;
};
const Grid& grid(int which);
Grid& drift();
float height(glm::vec2 p);                                   // 0 outside the hills
glm::vec3 normal(glm::vec2 p);

constexpr glm::vec2 kPeakLo{484, -78}, kPeakHi{844, 150}, kCanyonLo{-324, -290}, kCanyonHi{-84, 150};
// Open country between the regions: dry hills from the canyon to the valley, a coast with dunes from the canyon to the harbour, and the rise
// from the harbour to the mountain.
constexpr glm::vec2 kSteppeLo{-84, -290}, kSteppeHi{96, -86}, kCoastLo{-84, 120}, kCoastHi{96, 294}, kFootLo{346, 94}, kFootHi{484, 154};
constexpr float kFoot = 586, kRidge = 752, kGully = 36;      // Frost Peak: where it begins, its highest line, and the middle of the hollow the snow comes down
constexpr float kRiver = -204, kDam = -174.5f, kLake = 17, kMouth = -96;        // Red Canyon: the middle of the river, the dam, the height of the lake, and where the canyon opens
// The squares of the moving water and snow, 3 metres each.
constexpr float kSquare = 3;
constexpr glm::ivec2 kWater{80, 146}, kSnow{92, 76};
// What is seen of the hills, cut into pieces that can be drawn one by one. Corners three by three, in shares of `size` around `pos`.
struct Piece { glm::vec3 pos{0}, size{1}; int which = 0; bool rock = false; std::vector<glm::vec3> corners; };
const std::vector<Piece>& pieces();
// The flat ground of a region, as few rectangles as possible.
std::vector<glm::vec4> flats(int which);
} // namespace fr::land
