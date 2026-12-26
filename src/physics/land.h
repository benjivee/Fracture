#pragma once
// The hills: Red Canyon in the west with the red rocks behind it, Fire Mountain north of Green Valley, and the open country around them. Heights on a regular grid with two triangles in every square; the physics,
// the pictures and the water all use the same ones. Everything else in the world stands on flat ground at height 0, or on the open country between the regions.
#include <cstdint>
#include <glm/glm.hpp>
#include <vector>

namespace fr::land {
enum Which : int { Canyon, Steppe, Coast, Volcano, Mesa, Rocks, Shore, West, North, Corner, East, Count };
constexpr int kHills[] = {Canyon, Steppe, Coast, Volcano, Mesa, Rocks, Shore, West, North, Corner, East};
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
    std::vector<glm::vec3> triangles() const { return triangles(skip); }
    std::vector<glm::vec3> triangles(const std::vector<uint8_t>& without) const;       // the same without these squares
};
const Grid& grid(int which);
float height(glm::vec2 p);                                   // 0 outside the hills
glm::vec3 normal(glm::vec2 p);

constexpr glm::vec2 kCanyonLo{-324, -290}, kCanyonHi{-84, 150};
// Open country between the regions: dry hills from the canyon to the valley, and a coast with dunes from the canyon to the harbour.
constexpr glm::vec2 kSteppeLo{-84, -290}, kSteppeHi{96, -86}, kCoastLo{-84, 120}, kCoastHi{96, 294};
constexpr float kRiver = -204, kDam = -174.5f, kLake = 17, kMouth = -96;        // Red Canyon: the middle of the river, the dam, the height of the lake, and where the canyon opens
// The squares of the moving water, 3 metres each, from the north-west corner of the canyon. They reach far beyond it, over the industrial
// area and into the sea, so that a flood can run out there. The first `kCanyonWide` of a row lie in the canyon.
constexpr float kSquare = 3;
constexpr glm::ivec2 kWater{160, 164};
constexpr int kCanyonWide = 80;
// The bay and the shore behind it, where a tsunami runs in from the south: squares of 4 metres. They go far enough into the canyon, the
// valley and past the eastern end of the map for the wave to run out there.
constexpr float kBaySquare = 4;
constexpr glm::vec2 kBayLo{-324, -148};
constexpr glm::ivec2 kBay{280, 137};
// Fire Mountain: the middle of its crater, how far out the rim, the inner floor and the foot are, how high they are, and the way to the village that the lava takes.
constexpr glm::vec2 kVolcanoLo{36, -500}, kVolcanoHi{480, -290}, kCrater{168, -398};
constexpr float kRim = 21, kCraterFloor = 11, kFoot = 116, kTop = 58, kPit = 42;
// The squares of the lava, 3 metres each. They reach beyond the mountain into the woods of the valley, where the last of it runs out.
constexpr glm::ivec2 kLava{148, 94};
// The red rocks between the canyon and the desert with the Military Base.
constexpr glm::vec2 kMesaLo{-324, -314}, kMesaHi{36, -290};
// North of its western half the rock goes on as a table mountain, and the Military Base hides in it: three halls behind gates in the northern
// cliff, and behind the middle one a tunnel down to a bunker. The hills are thin skins, so the halls are simply rooms below them.
constexpr glm::vec2 kRocksLo{-324, -404}, kRocksHi{-114, kMesaLo.y};
constexpr float kHalls[] = {-213, -177, -141};               // the middles of the halls
constexpr float kHallHalf = 13, kHallHigh = 10, kGateHalf = 15, kHallBack = -366;        // the skin is open as wide as kGateHalf tells
constexpr float kTunnelHalf = 4, kTunnelEnd = -342, kBunkerFloor = -6, kBunkerHalf = 13, kBunkerBack = -318;
bool cave(glm::vec3 p);                                      // in one of these rooms, or in the walls round it
// The beach of the canyon. And the country round the map, where the land simply goes on: hills that start as high as the edge of the map is there,
// climb, and end behind their tops, where the sky takes over with more of the same (sky.frag). Nothing is built out there.
constexpr glm::vec2 kShoreLo{kCanyonLo.x, 148}, kShoreHi{kCanyonHi.x, kCoastHi.y};
constexpr float kBeyond = 204;                               // how wide it is
float beyond(glm::vec2 p);                                   // how far outside the map a point is; 0 inside
// Out there everybody turns round after a while. Which way back, as long as how urgent it is, up to 1. Zero on the map and near it.
glm::vec2 homeward(glm::vec2 p);
// What is seen of the hills, cut into pieces that can be drawn one by one. Corners three by three, in shares of `size` around `pos`.
struct Piece { glm::vec3 pos{0}, size{1}; int which = 0; bool rock = false; std::vector<glm::vec3> corners; };
const std::vector<Piece>& pieces();
// The flat ground of a region, as few rectangles as possible.
std::vector<glm::vec4> flats(int which);
} // namespace fr::land
