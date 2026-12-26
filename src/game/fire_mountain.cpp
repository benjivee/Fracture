// Fire Mountain: a volcano behind the woods of Green Valley, and Cinder Village on the plain east of it, right where the lava comes down. The shape of the
// mountain is in land.cpp, the lava in volcano.cpp.
#include "game/ramparts.h"
#include "game/district.h"
#include "game/city_buildings.h"
#include "game/garage.h"
#include "game/kit.h"
#include "game/region_buildings.h"
#include "game/shapes.h"
#include "game/structures.h"
#include "game/wild_buildings.h"
#include "materials/materials.h"
#include "physics/climate.h"
#include "physics/land.h"
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth), kAsphalt = static_cast<int>(Surface::Asphalt);
constexpr float kStreet = -398, kCross = 382;
float f(int i) { return static_cast<float>(i); }
float up(float x, float z) { return land::height({x, z}); }
}

void District::fireMountain() {
    Destruction& d = destruction_;
    hills(land::Volcano, kWild, static_cast<int>(Surface::Stone), glm::vec3(0));
    const glm::vec3 basalt(0.50f, 0.47f, 0.46f);
    street({338, kStreet - 4}, {442, kStreet + 4}, basalt);
    street({kCross - 4, kStreet + 4}, {kCross + 4, -334}, basalt);
    street({kCross - 4, -462}, {kCross + 4, kStreet - 4}, basalt);

    // North of the main street. The first ones stand right in the way of the lava.
    auto shape = [&](const ShapeSpec& s, glm::vec3 at) { buildShape(d, s, at); };
    shape(ShapeSpec{.name = "Mountain lodge", .plan = gridShape(4, 3, {4.2f, 4.2f}, [](int i, int j) { return i == 0 || j == 1; }), .levels = 3, .level = 3.1f, .skin = Skin::Banded, .paint = {0.40f, 0.24f, 0.13f}, .frame = {0.20f, 0.13f, 0.08f}, .top = Top::Slope, .yaw = 3.1415927f, .lift = 4, .beds = true}, {350, 0, -416});     // a T
    buildBrickHouse(d, "Cinder house 1", {370, 0, -412}, 6, 4, 1, {0.62f, 0.56f, 0.54f});
    buildShops(d, "Cinder shops", {402, 0, -412}, 5, {0.80f, 0.66f, 0.58f}, 1, {.bend = -0.5f, .less = {0, 1, 0, 1, 0}, .roof = static_cast<int>(Roof::Gable), .high = 2.0f, .tiles = {0.12f, 0.11f, 0.12f}});
    ObjectId bell = kNoObject;
    buildChurch(d, {426, 0, -384}, bell, "Cinder chapel");
    buildBrickHouse(d, "Cinder house 2", {368, 0, -436}, 6, 4, -1, {0.72f, 0.60f, 0.52f});
    buildBrickHouse(d, "Cinder house 3", {396, 0, -434}, 7, 4, -1, {0.56f, 0.54f, 0.56f});
    shape(ShapeSpec{.name = "Volcano observatory", .plan = ringShape(8, 2.6f, 6.4f), .levels = 3, .level = 3.6f, .skin = Skin::Stone, .paint = {0.66f, 0.64f, 0.60f}, .frame = {0.20f, 0.22f, 0.24f}, .top = Top::Dome, .wide = [](int l) { return l < 2 ? 1.0f : 0.82f; }}, {414, 0, -450});
    // South of it.
    buildBarn(d, {348, 0, -374}, "Sulphur barn");
    buildBrickHouse(d, "Cinder house 4", {368, 0, -384}, 5, 4, -1, {0.66f, 0.52f, 0.46f});
    buildFlats(d, "Cinder flats", {402, 0, -384}, 4, 3, {0.50f, 0.30f, 0.18f}, -1, {.bend = 0.3f, .less = {1, 0, 0, 1}, .roof = static_cast<int>(Roof::Mansard), .high = 2.2f, .tiles = {0.13f, 0.12f, 0.13f}});
    shape(ShapeSpec{.name = "Hot springs", .plan = waveShape(5, 4.4f, 4.6f, 0.9f), .levels = 1, .level = 3.8f, .skin = Skin::Glass, .paint = {0.16f, 0.34f, 0.36f}, .frame = {0.62f, 0.60f, 0.56f}, .top = Top::Garden}, {414, 0, -352});
    buildBrickHouse(d, "Cinder house 5", {364, 0, -352}, 6, 5, -1, {0.70f, 0.66f, 0.60f});
    buildWaterTower(d, {434, 0, -428});

    // Pools of hot water behind the springs.
    for (glm::vec2 p : {glm::vec2(404, -338), {418, -337}, {430, -340}}) {
        for (int i = 0; i < 9; ++i) {
            const float a = 0.698f * f(i);
            ObjectDesc o;
            o.name = "Basalt";
            o.shape = ShapeKind::Rock;
            o.size = glm::vec3(0.9f + 0.25f * f(i * 5 % 3));
            o.mat = M::Stone;
            o.tint = {0.36f, 0.34f, 0.34f};
            o.at = {{p.x + 3.6f * std::cos(a), o.size.y * 0.42f, p.y + 2.6f * std::sin(a)}, glm::angleAxis(f(i), glm::vec3(0, 1, 0))};
            physics_.add(o);
        }
    }
    drum({341, 0.452f, -366}, true, {0.62f, 0.05f, 0.03f});
    drum({342, 0.452f, -366.4f}, true, {0.62f, 0.05f, 0.03f});
    for (int i = 0; i < 4; ++i) pallet({340.0f, 0, -380 + 3.0f * f(i)}, i % 3);
    d.site("Cars", {kCross, 0, kStreet}, true);
    addCar(d, {361, 0.002f, kStreet - 2.2f}, true, {0.55f, 0.12f, 0.06f});
    addCar(d, {393, 0.002f, kStreet + 2.2f}, true, {0.12f, 0.26f, 0.42f});
    addCar(d, {420, 0.002f, kStreet - 2.2f}, true, {0.70f, 0.68f, 0.64f});
    addCar(d, {kCross + 2, 0.002f, -360}, false, {0.10f, 0.12f, 0.13f});
    d.site("Street", {kCross, 0, kStreet}, true);
    for (int i = 0; i < 5; ++i) addStreetLight(d, {348 + 21.0f * f(i), 0, kStreet + 5}, {0, 0, -1});
    d.site("Street", {kCross, 0, -360}, true);
    for (float z : {-376.0f, -346.0f, -424.0f, -450.0f}) addStreetLight(d, {kCross + 5, 0, z}, {-1, 0, 0});

    // What grows and lies there. Close to the crater nothing grows any more.
    uint32_t seed = 41;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    std::vector<glm::vec2> taken;
    int n = 0;
    for (int i = 0; i < 460; ++i) {
        const bool woods = i >= 330;                          // the pines of the valley climb on up its foot
        const glm::vec2 p = woods ? glm::vec2(random(98, 336), random(-352, -293)) : glm::vec2(random(44, 472), random(-494, -296));
        const float y = up(p.x, p.y), far = glm::distance(p, land::kCrater);
        if (far < land::kRim + 8 || climate::at(p).path > 0.02f || land::normal(p).y < 0.80f) continue;
        bool room = true;
        for (const auto& r : roads_) room &= p.x < r.lo.x - 2.5f || p.x > r.hi.x + 2.5f || p.y < r.lo.y - 2.5f || p.y > r.hi.y + 2.5f;
        for (glm::vec2 q : taken) room &= glm::distance(p, q) > 6;
        if (!room || !physics_.inside({p.x, y + 2.2f, p.y}, {2.2f, 1.6f, 2.2f}, {1, 0, 0, 0}, kNoObject).empty()) continue;
        taken.push_back(p);
        if (n++ % 16 == 0) d.site("Mountain side", {p.x, y, p.y}, true);
        const float r = random(0, 1), size = random(0.7f, 1.3f);
        const float green = climate::at(p).grass;
        if (r < (woods ? 1.5f : 0.60f) * green) addPine(d, {p.x, y - 0.06f, p.y}, size * 1.3f);
        else if (r < 0.95f * green) addBush(d, {p.x, y - 0.06f, p.y}, size, {0.17f, 0.17f, 0.07f});
        else {
            ObjectDesc o;
            o.name = "Basalt";
            o.shape = ShapeKind::Rock;
            o.size = glm::vec3(size * 1.5f);
            o.mat = M::Stone;
            o.tint = {0.30f, 0.27f, 0.27f};
            o.at = {{p.x, y + size * 0.6f, p.y}, glm::angleAxis(random(0, 6), glm::vec3(0, 1, 0))};
            o.dynamic = y == 0;
            if (o.dynamic) physics_.add(o);                  // on a slope it would roll away
            else Kit{d, {0, 0, 0}}.root(o);
        }
    }
}
} // namespace fr
