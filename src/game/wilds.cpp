// Red Canyon at the west end of the main street, a town below a dam, and the open country around it. The hills themselves are made in
// physics/land.cpp, the water that moves on them in slides.cpp.
#include "game/ramparts.h"
#include "game/shapes.h"
#include "game/city_buildings.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/region_buildings.h"
#include "game/structures.h"
#include "game/wild_buildings.h"
#include "physics/climate.h"
#include "physics/land.h"
#include "render/cells.h"
#include <cmath>
#include <glm/gtx/quaternion.hpp>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt), kStrata = static_cast<int>(Surface::Strata), kPaint = static_cast<int>(Surface::PaintedSmooth), kWild = static_cast<int>(Surface::Wild);
constexpr glm::vec3 kSand(1, 0, 0), kWhite(1.0f);           // on open ground the tint is the least of sand, snow and grass
float f(int i) { return static_cast<float>(i); }
float up(float x, float z) { return land::height({x, z}); }
}

// The hill itself, the flat ground around it, and its picture.
void District::hills(int which, int surface, int rock, glm::vec3 tint) {
    ObjectDesc o;
    o.name = "Hillside";
    o.shape = ShapeKind::Land;
    o.cell = which;
    o.mat = M::Stone;
    o.surface = surface;
    o.dynamic = false;
    physics_.add(o);
    for (const glm::vec4& r : land::flats(which)) fixed("Ground", {(r.x + r.z) * 0.5f, -0.5f, (r.y + r.w) * 0.5f}, {r.z - r.x, 1, r.w - r.y}, M::Stone, surface, tint);
    const auto& all = land::pieces();
    for (size_t i = 0; i < all.size(); ++i) if (all[i].which == which) {
        DrawItem d;
        d.cell = landCell(static_cast<int>(i));
        d.pos = all[i].pos;
        d.size = all[i].size;
        d.surface = all[i].rock ? rock : surface;
        d.tint = all[i].rock ? glm::vec3(which == land::Canyon || which == land::Mesa || which >= land::Rocks ? 1.0f : which == land::Coast ? 0.80f : 0.62f) : tint;
        paint_.push_back(d);
    }
}

void District::street(glm::vec2 lo, glm::vec2 hi, glm::vec3 tint) {
    const bool alongX = hi.x - lo.x > hi.y - lo.y;
    DrawItem d;
    d.pos = {(lo.x + hi.x) * 0.5f, 0.0f, (lo.y + hi.y) * 0.5f};
    d.size = {hi.x - lo.x, 0.06f, hi.y - lo.y};              // any lower, and the ground flickers through it from far away
    d.surface = kAsphalt;
    d.tint = tint;
    paint_.push_back(d);
    roads_.push_back({lo, hi});
    const float len = alongX ? d.size.x : d.size.z;
    for (float s = 3; s < len - 2; s += 7) line(alongX ? glm::vec3(lo.x + s, 0.022f, d.pos.z) : glm::vec3(d.pos.x, 0.022f, lo.y + s), alongX ? glm::vec3(2.8f, 0.05f, 0.14f) : glm::vec3(0.14f, 0.05f, 2.8f));
}

// ---------------------------------------------------------------- Red Canyon

void District::desert() {
    Destruction& d = destruction_;
    hills(land::Canyon, kWild, kStrata, kSand);
    fixed("Ground", {-64, -0.5f, 32}, {40, 1, 8}, M::Concrete, kAsphalt, glm::vec3(0.62f));
    street({-196, 28}, {-44, 36}, {0.86f, 0.74f, 0.62f});
    street({-300, 28}, {-212, 36}, {0.86f, 0.74f, 0.62f});
    street({-154, -58}, {-146, 28}, {0.90f, 0.76f, 0.62f});
    street({-154, 36}, {-146, 124}, {0.90f, 0.76f, 0.62f});
    // The river leaves through a gap in the rocks. Beyond it lie a beach and the open sea.
    hills(land::Shore, kWild, kStrata, glm::vec3(0));
    // The river, which is never quite dry. App::layWater() draws it.
    pools_.push_back({{land::kRiver - 13, land::kDam + 16}, {land::kRiver + 13, 150}, -1.2f});

    dam_ = buildDam(d);
    buildPowerHouse(d, {-190.5f, 0, -148});
    buildRoadBridge(d, "River bridge", {land::kRiver, 0, 32}, 17, -2.6f);
    buildRockArch(d, {-272, 0, 32});

    const glm::vec3 clay(1.45f, 0.86f, 0.56f), rose(1.40f, 0.72f, 0.52f), cream(1.75f, 1.35f, 0.95f), ochre(1.50f, 0.98f, 0.45f);
    buildAdobe(d, "Town hall of clay", {-166, 0, 16}, 5, 3, 2, -1, cream);
    buildAdobe(d, "Saloon", {-181, 0, 17}, 4, 3, 1, -1, rose);
    buildAdobe(d, "Trading post", {-134, 0, 17}, 5, 3, 1, -1, ochre);
    buildAdobe(d, "Clay house 1", {-166, 0, -6}, 3, 3, 1, -1, clay);
    buildAdobe(d, "Clay house 2", {-181, 0, -10}, 3, 3, 2, -1, ochre);
    buildAdobe(d, "Clay house 3", {-168, 0, -30}, 4, 3, 1, -1, rose);
    buildAdobe(d, "Clay house 4", {-133, 0, -8}, 3, 3, 2, -1, clay);
    buildAdobe(d, "Clay house 5", {-132, 0, -32}, 4, 3, 1, -1, cream);
    buildAdobe(d, "Canyon hotel", {-168, 0, 50}, 6, 3, 2, 1, clay);
    buildAdobe(d, "Clay house 6", {-184, 0, 74}, 3, 3, 1, 1, cream);
    buildAdobe(d, "Clay house 7", {-168, 0, 78}, 3, 3, 2, 1, rose);
    buildAdobe(d, "Desert school", {-128, 0, 74}, 5, 3, 2, 1, ochre);
    buildAdobe(d, "Ranch", {-238, 0, 62}, 4, 3, 1, 1, clay);
    buildAdobe(d, "Ranch barn", {-256, 0, 64}, 3, 3, 1, 1, rose);
    buildPetrolStation(d, {-124, 0, 50}, 1, 2);
    buildWaterTower(d, {-106, 0, 14});
    buildShops(d, "Desert motel", {-108, 0, -14}, 4, {1.15f, 0.72f, 0.50f}, -1, {.bend = 0.9f, .less = {1}, .roof = static_cast<int>(Roof::Vault), .high = 1.7f, .tiles = {0.52f, 0.28f, 0.16f}});
    d.site("Solar field", {-245, 0, -14}, true);
    for (int r = 0; r < 4; ++r) for (int i = 0; i < 7; ++i) addSolarPanel(d, {-274 + 6.4f * f(i), 0, -40 + 11.0f * f(r)});
    d.site("Cacti", {-240, 0, 0}, true);
    int n = 0;
    for (glm::vec2 p : {glm::vec2(-222, 6), {-228, 18}, {-291, 8}, {-286, -52}, {-240, -58}, {-222, -44}, {-262, 14}, {-290, 58}, {-284, 84}, {-262, 100}, {-244, 92}, {-226, 112}, {-222, 48}, {-272, 126}, {-296, 120}, {-190, 106}, {-176, 122}, {-134, 104}, {-116, 118},
                        {-96, 92}, {-98, 60}, {-94, -40}, {-112, -50}, {-188, -52}, {-186, -34}, {-120, 96}, {-160, 104}, {-98, -60}}) { addCactus(d, {p.x, 0, p.y}, 0.9f + 0.22f * f((n * 3) % 5), n); ++n; }
    for (int i = 0; i < 26; ++i) {                           // boulders that came off the cliffs
        ObjectDesc o;
        o.name = "Red rock";
        o.shape = ShapeKind::Rock;
        o.size = glm::vec3(0.9f + 0.45f * f(i * 7 % 5));
        o.mat = M::Stone;
        o.surface = kDirt;
        o.tint = {1.05f, 0.50f, 0.28f};
        const float x = i % 2 ? -300 + 5.0f * f(i * 5 % 17) : -186 + 6.0f * f(i * 7 % 16), z = i < 8 ? -72 + 3.0f * f(i % 3) : -50 + 7.7f * f(i * 11 % 24);
        if (std::abs(z - 32) < 7 || std::abs(x + 150) < 7 || !physics_.inside({x, 1.5f, z}, {2, 1, 2}, {1, 0, 0, 0}, kNoObject).empty()) continue;
        o.at = {{x, o.size.y * 0.5f + 0.02f, z}, glm::angleAxis(f(i), glm::vec3(0, 1, 0))};
        physics_.add(o);
    }
    for (int i = 0; i < 4; ++i) drum({-118.0f + 0.9f * f(i), 0.452f, 58.5f}, true, {0.62f, 0.05f, 0.03f});
    for (int i = 0; i < 4; ++i) pallet({-140.0f, 0, 60 + 3.0f * f(i)}, i % 3);
    d.site("Boats", {-204, 0, -210}, true);
    addCar(d, {-214, land::kLake - 0.30f, -214}, false, {0.60f, 0.10f, 0.06f}, VehicleKind::Boat);
    addCar(d, {-190, land::kLake - 0.30f, -236}, false, {0.10f, 0.32f, 0.50f}, VehicleKind::Boat);
    d.site("Cars", {-150, 0, 40}, true);
    addCar(d, {-142.5f, 0.002f, -20}, false, {0.55f, 0.30f, 0.08f});
    addCar(d, {-157.5f, 0.002f, 64}, false, {0.16f, 0.30f, 0.20f});
    addCar(d, {-184, 0.002f, 40}, true, {0.75f, 0.45f, 0.04f});
}

// ---------------------------------------------------------------- the country between the regions

// Nothing here begins or ends at a line. What grows, and how much of it, follows the same numbers as the ground (climate.h).
void District::country() {
    Destruction& d = destruction_;
    for (int k : {land::Steppe, land::Coast}) hills(k, kWild, k == land::Steppe ? kStrata : static_cast<int>(Surface::Stone), glm::vec3(0));
    // And the country outside the map, which looks as if it went on for ever.
    for (int k : {land::West, land::North, land::Corner, land::East}) hills(k, kWild, kStrata, glm::vec3(0));
    constexpr float kSea = -1.6f;                            // as in regions.cpp
    const glm::vec2 lo = kLo - land::kBeyond, hi = kHi + land::kBeyond;
    fixed("Seabed", {(lo.x + hi.x) * 0.5f, -9.5f, 392}, {hi.x - lo.x, 1, 200}, M::Stone, kDirt, {0.55f, 0.52f, 0.42f});
    pools_.push_back({{lo.x, 150}, {land::kShoreHi.x, 292}, kSea});
    fixed("Seabed", {(342 + kHi.x) * 0.5f, -9.5f, 223}, {kHi.x - 342, 1, 138}, M::Stone, kDirt, {0.55f, 0.52f, 0.42f});        // below the quay of East City
    pools_.push_back({{342, 154}, {kHi.x, 292}, kSea});
    pools_.push_back({{kHi.x, 134}, {hi.x, 292}, kSea});
    pools_.push_back({{lo.x, 292}, {hi.x, 492}, kSea});

    uint32_t seed = 77;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    std::vector<glm::vec2> taken;
    auto room = [&](glm::vec2 p, float apart) {
        const glm::vec3 at(p.x, up(p.x, p.y), p.y);
        if (climate::at(p).path > 0.02f || land::normal(p).y < 0.86f) return false;
        for (const auto& r : roads_) if (p.x > r.lo.x - 2 && p.x < r.hi.x + 2 && p.y > r.lo.y - 2 && p.y < r.hi.y + 2) return false;
        for (glm::vec2 q : taken) if (glm::distance(p, q) < apart) return false;
        if (!physics_.inside(at + glm::vec3(0, 2.2f, 0), {1.6f, 1.6f, 1.6f}, {1, 0, 0, 0}, kNoObject).empty()) return false;
        taken.push_back(p);
        return true;
    };
    auto rock = [&](glm::vec2 p, float size, glm::vec3 tint) {
        const glm::vec3 at(p.x, up(p.x, p.y) + size * 0.42f, p.y);
        if (up(p.x, p.y) != 0) { Kit k{d, {0, 0, 0}}; addBoulder(k, at, size, random(0, 6), -1, tint); return; }         // on a slope it would roll away
        ObjectDesc o;
        o.name = "Boulder";
        o.shape = ShapeKind::Rock;
        o.size = glm::vec3(size);
        o.mat = M::Stone;
        o.tint = tint;
        o.at = {at, glm::angleAxis(random(0, 6), glm::vec3(0, 1, 0))};
        physics_.add(o);
    };
    struct Patch { glm::vec2 lo, hi; int tries; const char* name; };
    const Patch patches[] = {{{-140, -92}, {94, 20}, 150, "Dry country"}, {{-82, -272}, {94, -90}, 230, "Dry hills"}, {{-136, 44}, {94, 142}, 150, "Dunes"},
                             {{98, -88}, {450, -76}, 60, "Edge of the city"}, {{-20, -400}, {33, -315}, 30, "Edge of the base"},
                             {{-404, -480}, {-326, 140}, 70, "Desert in the west"}, {{-320, -590}, {60, -503}, 70, "Desert in the north"}, {{60, -610}, {470, -503}, 150, "Woods in the north"},
                             {{484, -410}, {730, -294}, 130, "Woods behind the airport"}, {{739, -286}, {850, 130}, 170, "Hills in the east"}};
    int n = 0;
    for (const Patch& a : patches) for (int i = 0; i < a.tries; ++i) {
        const glm::vec2 p(random(a.lo.x, a.hi.x), random(a.lo.y, a.hi.y));
        if (p.x > kDistrictLo.x - 3 && p.y > kDistrictLo.y - 3 && p.y < kDistrictHi.y + 3 && p.x < kDistrictHi.x) continue;
        if (!room(p, 5)) continue;
        if (i % 16 == 0 || taken.size() == 1) d.site(a.name, {p.x, up(p.x, p.y), p.y}, true);
        const climate::Place c = climate::at(p);
        const glm::vec3 at(p.x, up(p.x, p.y) - 0.06f, p.y);
        const float r = random(0, 1), size = random(0.7f, 1.35f);
        ++n;
        if (p.x > 342 || p.y < -500 && c.sand < 0.3f) {
            if (r < (p.y < -290 || p.x > kHi.x ? 0.72f : 0.35f)) addPine(d, at, size * 1.35f);
            else if (r < 0.80f) addBush(d, at, size, {0.12f, 0.19f, 0.06f});
            else rock(p, size, glm::vec3(0.8f));
        } else if (p.y > 118) {
            if (p.y < 141 && r < 0.45f) addPalm(d, at, size * 1.15f, n);
            else if (r < 0.75f) addBush(d, at, size * 0.8f, {0.24f, 0.27f, 0.11f});
            else rock(p, size * 0.8f, {0.9f, 0.82f, 0.68f});
        } else if (r < 0.75f * c.sand * c.sand) addCactus(d, at, size, n);
        else if (r < 0.62f + 0.2f * c.sand) addBush(d, at, size, glm::mix(glm::vec3(0.13f, 0.20f, 0.06f), glm::vec3(0.30f, 0.25f, 0.11f), std::min(1.0f, c.sand * 1.4f)));
        else if (r < 0.90f && c.sand < 0.45f) addTree(d, at, size * 1.1f, n);
        else rock(p, size * 1.2f, glm::mix(glm::vec3(0.85f), glm::vec3(1.05f, 0.62f, 0.42f), c.sand));
    }
    // What people left on the beach.
    d.site("Beach", {10, 0, 146}, true);
    const glm::vec3 stripes[] = {{0.70f, 0.10f, 0.05f}, {0.08f, 0.30f, 0.50f}, {0.78f, 0.55f, 0.08f}, {0.10f, 0.42f, 0.25f}};
    for (int i = 0; i < 11; ++i) {
        const float x = -52 + 13.0f * f(i) + 3.0f * f(i * 5 % 3), z = 147.5f + 1.2f * f(i * 7 % 4);
        addParasol(d, {x, up(x, z) - 0.05f, z}, stripes[i % 4]);
        ObjectDesc o;
        o.name = "Deck chair";
        o.size = {0.62f, 0.30f, 1.8f};
        o.mat = M::Wood;
        o.fill = 0.2f;
        o.surface = kPaint;
        o.tint = {0.85f, 0.80f, 0.70f};
        o.at.pos = {x + 1.1f, up(x + 1.1f, z + 0.3f) + 0.18f, z + 0.3f};
        physics_.add(o);
    }
    d.site("Boats", {40, 0, 170}, true);
    addCar(d, {30, -1.9f, 172}, false, {0.10f, 0.32f, 0.50f}, VehicleKind::Boat);
    addCar(d, {-14, -1.9f, 176}, false, {0.75f, 0.45f, 0.04f}, VehicleKind::Boat);
}
} // namespace fr
