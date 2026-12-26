// The new half of the city, east and south of the old one, down to the sea: twenty-two blocks between the same streets, which go on here,
// and one more along the water. The tallest tower of the world stands here.
#include "game/ramparts.h"
#include "game/shapes.h"
#include "game/blocks.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/region_buildings.h"
#include "game/structures.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kRoad = 4, kWalk = 6;                        // half a road, and half a road with its pavements
constexpr float kAvenues[] = {390, 446, 502, 558, 614, 670, 726}, kStreets[] = {-24, 32, 88, 144};
constexpr float kColumns[] = {474, 530, 586, 642, 698}, kRows[] = {-52, 4, 60, 116};
constexpr float kOld = 452, kSouth = 94, kSea = 150, kBase = 0.15f;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth);
constexpr glm::vec3 kGrass(0, 0, 1), kGrey(0.30f, 0.32f, 0.34f), kWhite(0.84f, 0.84f, 0.82f), kPlot(0.80f, 0.79f, 0.76f);
constexpr glm::vec4 kBasin{626, -60, 652, -46}, kPond{520, 52, 540, 68};              // the swimming pool and the pond: x and z from, x and z to
constexpr float kBasinDeep = -2.6f, kPondDeep = -0.75f;
float f(int i) { return static_cast<float>(i); }
template <class A> float nearest(const A& lines, float v) { float d = 1e9f; for (float l : lines) d = std::min(d, std::abs(v - l)); return d; }
bool in(glm::vec4 r, float x, float z) { return x > r.x && x < r.z && z > r.y && z < r.w; }

// A stone hall behind a row of columns, with a flat gable.
void buildMuseum(Destruction& d, glm::vec3 at, float front) {
    d.site("Museum", at);
    Kit k{d, at, front};
    const glm::vec3 stone(0.80f, 0.75f, 0.64f);
    std::vector<Furniture> inside;
    const float top = addBlock(k, {6, 3, 2, 5, 4.6f, stone, kGrey, stone, false, 2}, 2, &inside, Item::Cabinet), L = 30, D = 15, high = 7.6f, z = -D * 0.5f - 3.6f;
    parapet(k, L, D, top, 0.9f, stone, 5);
    k.drum("Drum", {0, top, 0}, 5.4f, 5.4f, 1.8f, M::Concrete, stone, 0.06f);
    addDome(k, {0, top + 1.8f, 0}, 5.2f, 4.6f, {0.26f, 0.42f, 0.36f}, 6);
    k.footing({0, 0, z - 0.4f}, {22, 0.7f, 5.2f}, kBase + 0.15f);
    k.footing({0, 0, z - 3.6f}, {24, 0.5f, 1.2f}, kBase);
    for (int i = 0; i < 6; ++i) {
        const float x = (f(i) - 2.5f) * 4;
        k.part("Pedestal", {x, kBase + 0.40f, z - 1.4f}, {1.3f, 0.5f, 1.3f}, M::Stone);
        for (int r = 0; r < 4; ++r) {                        // drums on top of each other, as in the old days
            ObjectDesc o = Kit::desc("Column", k.place({x, kBase + 0.65f + (f(r) + 0.5f) * (high - 0.65f) / 4, z - 1.4f}), {0.95f, (high - 0.65f) / 4, 0.95f}, M::Stone);
            o.shape = ShapeKind::Cylinder;
            o.tint = {1.75f, 1.68f, 1.55f};
            k.add(o);
        }
        k.painted("Column", {x, kBase + 0.15f + (high - 0.15f) * 0.5f, z + 1.4f}, {0.5f, high - 0.15f, 0.5f}, M::Concrete, stone);
        k.painted("Beam", {x, kBase + high + 0.35f, z}, {0.6f, 0.7f, 3.8f}, M::Concrete, stone);
    }
    for (int i = 0; i < 5; ++i) k.painted("Porch roof", {(f(i) - 2) * 4, kBase + high + 0.85f, z}, {4, 0.3f, 4.4f}, M::Concrete, stone, 0, 0.6f);
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 4 - r; ++i) k.painted("Gable", {4.4f * (f(i) - 1.5f + 0.5f * f(r)), kBase + high + 1.0f + 0.35f + 0.7f * f(r), z - 1.5f}, {4.4f, 0.7f, 0.8f}, M::Concrete, stone, 0, 0.6f);
    sign(k, Sign::Museum, {0, kBase + high + 1.7f, z - 2.0f}, {7, 1.1f, 0.2f}, {0.30f, 0.05f, 0.05f});
    furnish(d, at, inside);
}

void buildTheater(Destruction& d, glm::vec3 at, float front) {
    d.site("Theater", at);
    Kit k{d, at, front, {0.86f, 0.44f, 0.36f}};
    std::vector<Furniture> inside;
    const float top = addBlock(k, {5, 3, 2, 5.5f, 4.4f, {0.40f, 0.07f, 0.08f}, kGrey, {0.86f, 0.70f, 0.36f}, true, 1}, 2, &inside, Item::Sofa), L = 27.5f, D = 16.5f;
    parapet(k, L, D, top, 0.8f, {0.86f, 0.70f, 0.36f}, 5.5f);
    // The high house over the stage, where the scenery hangs.
    const glm::vec3 red(0.40f, 0.10f, 0.09f);
    for (float e : {-1.0f, 1.0f}) {
        for (int i = 0; i < 3; ++i) k.sheet("Stage wall", {(f(i) - 1) * 4, top + 2.25f, 2.75f + e * 3.8f}, {4, 4.5f, 0.2f}, red);
        for (int i = 0; i < 2; ++i) k.sheet("Stage wall", {e * 5.9f, top + 2.25f, 2.75f + (f(i) - 0.5f) * 3.7f}, {0.2f, 4.5f, 3.7f}, red);
    }
    for (int i = 0; i < 3; ++i) k.sheet("Stage roof", {(f(i) - 1) * 4, top + 4.6f, 2.75f}, {4, 0.2f, 8}, kGrey);
    addRoof(k, Roof::Mansard, {0, top + 4.7f, 2.75f}, 12.4f, 8.4f, 2.8f, {0.22f, 0.09f, 0.10f}, false, 2);
    for (float x : {-1.0f, 1.0f}) { const glm::vec3 c(x * (L * 0.5f - 2.0f), top, -D * 0.5f + 2.0f); k.drum("Drum", c, 1.7f, 1.7f, 1.6f, M::Concrete, {0.86f, 0.70f, 0.36f}, 0.2f); addDome(k, c + glm::vec3(0, 1.6f, 0), 1.7f, 1.8f, {0.62f, 0.44f, 0.12f}, 4); }
    canopy(k, {0, 0, -D * 0.5f - 2.8f}, 12, 3.8f, 3.4f, {0.75f, 0.45f, 0.04f});
    sign(k, Sign::Theater, {0, top + 0.35f, -D * 0.5f - 0.11f}, {9, 1.5f, 0.2f}, {0.45f, 0.03f, 0.10f});
    furnish(d, at, inside);
}

void buildCasino(Destruction& d, glm::vec3 at, float front) {
    d.site("Casino", at);
    Kit k{d, at, front};
    const glm::vec3 gold(0.80f, 0.55f, 0.12f), plum(0.24f, 0.04f, 0.16f);
    std::vector<Furniture> inside;
    const float top = addBlock(k, {5, 2, 3, 6, 3.8f, plum, gold, gold, false, 1}, 2, &inside, Item::Table), L = 30, D = 12;
    parapet(k, L, D, top, 0.7f, gold, 6);
    k.painted("Front", {0, top + 1.8f, -D * 0.5f + 0.15f}, {11, 3.6f, 0.3f}, M::Concrete, plum, 0, 0.6f);
    sign(k, Sign::Casino, {0, top + 1.9f, -D * 0.5f - 0.11f}, {10, 2.4f, 0.2f}, {0.62f, 0.05f, 0.08f});
    for (float x : {-1.0f, 1.0f}) for (float zz : {-1.0f, 1.0f}) if (x > 0 || zz < 0) {      // onion towers at the corners, but for the one with the stairs
        const glm::vec3 c(x * (L * 0.5f - 1.7f), top, zz * (D * 0.5f - 1.7f));
        k.drum("Drum", c, 1.2f, 1.2f, 2.4f, M::Concrete, plum, 0.2f);
        k.drum("Onion", c + glm::vec3(0, 2.4f, 0), 1.75f, 1.45f, 0.9f, M::Steel, gold, 0.02f);
        addCone(k, c + glm::vec3(0, 3.3f, 0), 1.45f, 2.4f, gold, 3);
    }
    addDome(k, {0, top, 1}, 4.2f, 4.4f, gold, 6);
    for (int i = 0; i < 6; ++i) for (int q = 0; q < 2; ++q) k.painted("Lamp", {(f(i) - 2.5f) * 6 * (i == 0 || i == 5 ? 0.985f : 1), kBase + 5.7f + 3.8f * (f(q) - 0.5f), -D * 0.5f - 0.38f}, {0.3f, 1.6f, 0.28f}, M::Plastic, {0.95f, 0.62f, 0.10f}, 1);
    canopy(k, {0, 0, -D * 0.5f - 3.2f}, 9, 4.4f, 3.2f, gold);
    furnish(d, at, inside);
}

void buildFoodHall(Destruction& d, glm::vec3 at, float front) {
    d.site("Food hall", at);
    Kit k{d, at, front, {1.0f, 0.86f, 0.70f}};
    std::vector<Furniture> inside;
    const float top = addBlock(k, {6, 3, 1, 6, 4.8f, {0.18f, 0.40f, 0.20f}, {0.12f, 0.30f, 0.16f}, kWhite, true, 1}, 3, &inside, Item::Shelf), L = 36, D = 18;
    addRoof(k, Roof::Saw, {0, top, 0.4f}, L - 0.4f, D - 1.2f, 2.6f, {0.70f, 0.72f, 0.70f}, true, 6);
    for (int i = 0; i < 2; ++i) k.painted("Front", {(f(i) - 0.5f) * 5, top + 1.3f, -D * 0.5f + 0.15f}, {5, 2.6f, 0.3f}, M::Concrete, {0.12f, 0.30f, 0.16f}, 0, 0.6f);
    sign(k, Sign::Food, {0, top + 1.3f, -D * 0.5f - 0.11f}, {7, 1.9f, 0.2f}, {0.60f, 0.12f, 0.03f});
    canopy(k, {3, 0, -D * 0.5f - 2.6f}, 8, 3.4f, 3.2f, {0.12f, 0.30f, 0.16f});
    furnish(d, at, inside);
}

// The house of the swimming pool, with the changing rooms, and a diving tower at the deep end of the water.
void buildPoolHouse(Destruction& d, glm::vec3 at, float front) {
    d.site("Swimming pool", at);
    Kit k{d, at, front};
    const glm::vec3 blue(0.06f, 0.34f, 0.52f);
    const float top = addBlock(k, {5, 1, 1, 5, 3.4f, kWhite, blue, kWhite, false, 1}, 2), D = 5;
    addRoof(k, Roof::Barrels, {0, top, 0.3f}, 25, D - 0.7f, 1.0f, {0.20f, 0.50f, 0.62f}, true, 5);      // waves
    k.painted("Front", {0, top + 1.0f, -D * 0.5f + 0.15f}, {8, 2.0f, 0.3f}, M::Concrete, blue, 0, 0.6f);
    sign(k, Sign::Pool, {0, top + 1.0f, -D * 0.5f - 0.11f}, {6, 1.5f, 0.2f}, blue);
}
void buildDivingTower(Destruction& d, glm::vec3 at) {        // the boards point to -x
    d.site("Diving tower", at);
    Kit k{d, at};
    k.footing({0, 0, 0}, {3.4f, 0.8f, 4.4f}, kBase);
    for (float z : {-1.6f, 1.6f}) k.painted("Column", {0.6f, kBase + 3.6f, z}, {0.6f, 7.2f, 0.6f}, M::Concrete, kWhite);
    k.painted("Beam", {0.6f, kBase + 3.0f, 0}, {0.5f, 0.4f, 2.6f}, M::Concrete, kWhite);
    k.painted("Diving board", {-1.1f, kBase + 3.27f, 0}, {4.0f, 0.14f, 1.2f}, M::Wood, {0.10f, 0.42f, 0.62f});
    k.painted("Platform", {-0.5f, kBase + 7.32f, 0}, {4.4f, 0.24f, 4.0f}, M::Concrete, {0.10f, 0.42f, 0.62f}, 0, 0.6f);
    for (float z : {-1.9f, 1.9f}) k.bar("Rail", {-0.2f, kBase + 7.94f, z}, {3.4f, 1.0f, 0.08f}, kWhite);
}

// A pillar of stones with a golden ball, in the middle of the pond.
void buildMonument(Destruction& d, glm::vec3 at) {
    d.site("Monument", at);
    Kit k{d, at};
    k.footing({0, 0, 0}, {3.2f, 1.4f, 3.2f}, 0.35f);
    for (int i = 0; i < 6; ++i) k.part("Stone", {0, 0.35f + (f(i) + 0.5f) * 1.5f, 0}, glm::vec3(1.7f - 0.16f * f(i), 1.5f, 1.7f - 0.16f * f(i)), M::Stone);
    ObjectDesc o = Kit::desc("Golden ball", k.place({0, 0.35f + 9.0f + 0.69f, 0}), glm::vec3(1.4f), M::Steel);
    o.shape = ShapeKind::Sphere;
    o.fill = 0.2f;
    o.surface = kPaint;
    o.tint = {0.85f, 0.58f, 0.10f};
    k.add(o);
}
constexpr float kTurned = 3.14159265f;                       // the way in is at +z
} // namespace

void District::eastGround() {
    // Cut along every kerb, as in the old half (city.cpp).
    std::vector<float> xs{346, 386, kOld, kEastHi.x}, zs{-80, -74, kSouth, 98, 106, kSea, kEastHi.y};
    for (float a : kAvenues) for (float o : {-kWalk, -kRoad, kRoad, kWalk}) xs.push_back(a + o);
    for (float s : kStreets) for (float o : {-kWalk, -kRoad, kRoad, kWalk}) if (s + o != kSouth) zs.push_back(s + o);
    for (glm::vec4 r : {kBasin, kPond}) { xs.insert(xs.end(), {r.x, r.z}); zs.insert(zs.end(), {r.y, r.w}); }
    xs.push_back(342);
    const Soil road{0, kAsphalt, glm::vec3(0.62f)}, walk{0.12f, -1, glm::vec3(1.05f)}, plot{0, -1, kPlot}, lawn{0.02f, kWild, kGrass}, basin{kBasinDeep, -1, {0.42f, 0.66f, 0.74f}}, pond{kPondDeep, -1, {0.50f, 0.56f, 0.54f}}, none{-99, 0, {}};
    pave(xs, zs, [&](float x, float z) {
        if (x < kOld && z < kSouth) return none;             // the old half
        if (in(kBasin, x, z)) return basin;
        if (in(kPond, x, z)) return pond;
        const float a = nearest(kAvenues, x), s = nearest(kStreets, z);
        if (x < 386 && z > 98 && z < 106) return road;       // where the street along the harbour comes in
        if (z > kSea || z < -74 || x > 732) return lawn;
        if (a < kWalk && s < kWalk) return a < kRoad || s < kRoad ? road : walk;
        if (a < kRoad || s < kRoad) return road;
        if (a < kWalk || s < kWalk) return walk;
        const float c = nearest(kColumns, x);
        const auto block = [&](float cx, float cz) { return std::abs(x - cx) < 22 && std::abs(z - cz) < 22; };
        const bool green = block(530, 60) || block(586, -52) || block(698, -52) || block(698, 60) || block(530, 116) || (x < 384 && z > 108);
        return green && (c < 22 || x < 384) ? lawn : plot;
    });
    for (float a : kAvenues) roads_.push_back({{a - kRoad, a < 450 ? kSouth : -74.0f}, {a + kRoad, 148}});
    for (float s : kStreets) roads_.push_back({{s > 100 ? 346.0f : kOld, s - kRoad}, {730, s + kRoad}});
    roads_.push_back({{342, 98}, {386, 106}});
    // The sides of the pool and of the pond, steps out of the one and a low slope out of the other.
    auto basinWalls = [&](glm::vec4 r, float deep, glm::vec3 tint) {
        const glm::vec2 mid((r.x + r.z) * 0.5f, (r.y + r.w) * 0.5f), size(r.z - r.x, r.w - r.y);
        for (float e : {-1.0f, 1.0f}) {
            fixed("Pool side", {mid.x, deep * 0.5f - 0.02f, mid.y + e * (size.y * 0.5f - 0.1f)}, {size.x, -deep + 0.3f, 0.2f}, M::Concrete, kPaint, tint);
            fixed("Pool side", {mid.x + e * (size.x * 0.5f - 0.1f), deep * 0.5f - 0.02f, mid.y}, {0.2f, -deep + 0.3f, size.y - 0.4f}, M::Concrete, kPaint, tint);
        }
        sea({r.x, r.y}, {r.z, r.w}, -0.18f);
        pools_.push_back({{r.x, r.y}, {r.z, r.w}, -0.18f});
    };
    basinWalls(kBasin, kBasinDeep, {0.45f, 0.72f, 0.82f});
    basinWalls(kPond, kPondDeep, {0.62f, 0.60f, 0.55f});
    for (int i = 0; i < 9; ++i) {                            // the whole shallow end, wide steps
        const float y = kBasinDeep + 0.28f * f(i + 1) + 0.02f, x = kBasin.x + 0.2f + 0.45f * (8.5f - f(i));
        fixed("Pool steps", {x, (y + kBasinDeep) * 0.5f, (kBasin.y + kBasin.w) * 0.5f}, {0.45f, y - kBasinDeep, kBasin.w - kBasin.y - 0.4f}, M::Concrete, kPaint, {0.50f, 0.74f, 0.82f});
    }
    for (int i = 0; i < 2; ++i) fixed("Pond steps", {(kPond.x + kPond.z) * 0.5f, kPondDeep + 0.13f * f(i + 1), kPond.y + 0.2f + 0.4f * (1.5f - f(i))}, {6, 0.26f * f(i + 1), 0.4f}, M::Concrete, -1, glm::vec3(0.8f));
    for (int i = 1; i < 5; ++i) line({(kBasin.x + kBasin.z) * 0.5f + 2, kBasinDeep + 0.012f, kBasin.y + 2.8f * f(i)}, {20, 0.03f, 0.25f}, {0.04f, 0.12f, 0.30f});
    // A quay with a railing along the sea, and a hedge towards the hills behind the airport.
    fixed("Quay wall", {(342 + kEastHi.x) * 0.5f, -5.0f, kEastHi.y}, {kEastHi.x - 342, 10.0f, 1.2f}, M::Stone, -1, glm::vec3(0.9f));
    buildRailing(destruction_, "Railing", {(342 + kEastHi.x) * 0.5f, 0, kEastHi.y}, {kEastHi.x - 342, 1, 0.1f}, 1.1f, {0.16f, 0.18f, 0.20f});
    buildRampart(destruction_, "Hedge", {688, 0.9f, kEastLo.y}, {96, 1.8f, 1.2f}, {.mat = M::Wood, .surface = static_cast<int>(Surface::Leaves), .tint = {0.09f, 0.17f, 0.05f}, .fill = 0.05f});
}

void District::eastStreets() {
    auto clear = [](const auto& lines, float v) { return nearest(lines, v) > 9; };
    for (float a : kAvenues) for (float z = a < 450 ? 98.0f : -71.0f; z < 140; z += 7) if (clear(kStreets, z)) line({a, 0.012f, z}, {0.14f, 0.03f, 2.8f});
    for (float s : kStreets) for (float x = s > 100 ? 350.0f : 455.0f; x < 718; x += 7) if (clear(kAvenues, x)) line({x, 0.012f, s}, {2.8f, 0.03f, 0.14f});
    for (float a : kAvenues) for (int i = 0; i < 7 && a > 450 && a < 720; ++i) {               // crossings on the main street
        const float t = -3.0f + f(i);
        for (float e : {-1.0f, 1.0f}) {
            line({a + e * 6.4f, 0.012f, 32 + t}, {2.4f, 0.03f, 0.5f});
            line({a + t, 0.012f, 32 + e * 6.4f}, {0.5f, 0.03f, 2.4f});
        }
    }
    Destruction& d = destruction_;
    for (float a : kAvenues) for (float r : kRows) {
        if (a < 450 && r < kSouth) continue;
        d.site("Street", {a, 0, r}, true);
        for (float o : {-12.0f, 12.0f}) addStreetLight(d, {a + (o < 0 ? -5.0f : 5.0f), 0, r + o}, {o < 0 ? 1.0f : -1.0f, 0, 0});
    }
    for (float s : kStreets) for (float c : kColumns) {
        d.site("Street", {c, 0, s}, true);
        for (float o : {-12.0f, 12.0f}) addStreetLight(d, {c + o, 0, s + (o < 0 ? -5.0f : 5.0f)}, {0, 0, o < 0 ? 1.0f : -1.0f});
        if (s == 32) for (float e : {-1.0f, 1.0f}) addTrafficLight(d, {c + e * 22.8f, 0, 32 + e * 5}, -e);
    }
    const glm::vec3 paints[] = {{0.30f, 0.010f, 0.012f}, {0.012f, 0.032f, 0.105f}, {0.70f, 0.71f, 0.70f}, {0.012f, 0.013f, 0.015f}, {0.40f, 0.42f, 0.44f}, {0.018f, 0.055f, 0.040f}, {0.115f, 0.120f, 0.128f}};
    d.site("Cars", {586, 0, 32}, true);
    int n = 0;
    auto car = [&](float x, float z, bool alongX, VehicleKind k = VehicleKind::Car) { addCar(d, {x, 0.002f, z}, alongX, k == VehicleKind::Car ? paints[(n * 5 + n / 7) % 7] : glm::vec3(0), k); ++n; };
    for (float x : {464.0f, 486.0f, 520.0f, 541.0f, 575.0f, 598.0f, 634.0f, 690.0f}) car(x, 29.1f, true);
    for (float x : {470.0f, 512.0f, 548.0f, 604.0f, 655.0f, 706.0f}) car(x, 34.9f, true);
    for (float x : {472.0f, 590.0f, 645.0f}) car(x, 85.1f, true);
    for (float z : {-60.0f, -8.0f, 12.0f, 52.0f, 108.0f}) car(505.0f, z, false);
    for (float z : {-44.0f, 0.0f, 70.0f, 124.0f}) car(610.9f, z, false);
    for (int i = 0; i < 6; ++i) car(626.0f + 5.6f * f(i), 134, false);                         // in front of the food hall and by the sea
    d.site("Service vehicles", {418, 0, 116}, true);
    for (float x : {404.0f, 409.0f, 414.0f}) car(x, 129, false, VehicleKind::Bus);
    car(586, 34.9f, true, VehicleKind::Bus);
    car(500, -26.9f, true, VehicleKind::Ambulance);
    car(560.9f, 60, false, VehicleKind::PoliceCar);
}

void District::eastCity() {
    eastGround();
    eastStreets();
    Destruction& d = destruction_;
    auto shape = [&](const ShapeSpec& s, glm::vec3 at) { buildShape(d, s, at); };
    // The north side of the main street: the high towers.
    shape(ShapeSpec{.name = "Eastgate tower", .plan = gridShape(3, 3, {6.5f, 6.5f}), .levels = 9, .level = 6.2f, .skin = Skin::Stone, .paint = {0.46f, 0.36f, 0.30f}, .top = Top::Garden, .there = [](int c, int l) { static constexpr int until[9] = {2, 3, 4, 9, 9, 5, 8, 7, 6}; return l < until[c]; }, .lift = 4}, {474, 0, 8});      // terraces wind up around it
    shape(ShapeSpec{.name = "Expanse tower", .plan = gridShape(3, 3, {5.6f, 5.6f}), .levels = 27, .level = 6.4f, .skin = Skin::Glass, .paint = {0.10f, 0.26f, 0.30f}, .top = Top::Pyramid, .wide = [](int l) { return 1.0f - 0.011f * f(l); }, .twist = 0.013f, .lift = 4, .heavy = 1.15f}, {530, 0, 5});      // it turns as it rises
    buildCasino(d, {586, 0, 12}, -1);
    shape(ShapeSpec{.name = "Casino hotel", .plan = waveShape(4, 5.0f, 5.4f, 0.55f), .levels = 6, .level = 6.2f, .skin = Skin::Stone, .paint = {0.42f, 0.14f, 0.20f}, .top = Top::Ring, .lift = 0, .beds = true}, {586, 0, -9});      // a wave
    shape(ShapeSpec{.name = "Prism tower", .plan = ringShape(6, 3.4f, 8.2f), .levels = 16, .level = 6.4f, .skin = Skin::Glass, .paint = {0.44f, 0.24f, 0.12f}, .top = Top::Crown, .wide = [](int l) { return 1.0f - 0.020f * f(l); }}, {633, 0, 9});      // six sides that lean together
    shape(ShapeSpec{.name = "Copper tower", .plan = stadiumShape(2, 5.0f, 5.6f, 3), .levels = 11, .level = 6.4f, .skin = Skin::Glass, .paint = {0.18f, 0.34f, 0.26f}, .top = Top::Slope, .lift = 1}, {654, 0, -8});      // rounded ends
    shape(ShapeSpec{.name = "Office park west", .plan = gridShape(4, 3, {4.6f, 4.6f}, [](int i, int j) { return i == 0 || i == 3 || j == 1; }), .levels = 5, .level = 3.1f, .skin = Skin::Banded, .paint = {0.52f, 0.52f, 0.50f}, .top = Top::Plain, .yaw = kTurned, .lift = 4}, {688, 0, 12});      // an H
    shape(ShapeSpec{.name = "Office park east", .plan = gridShape(3, 4, {4.4f, 4.4f}, [](int i, int j) { return i == 0 || j == 3 || (i == 1 && j == 2); }), .levels = 6, .level = 3.1f, .skin = Skin::Glass, .paint = {0.10f, 0.20f, 0.22f}, .frame = {0.20f, 0.30f, 0.32f}, .top = Top::Slope, .yaw = kTurned, .there = [](int c, int l) { return l < 6 - c / 2 || c < 4; }, .lift = 3}, {709, 0, -4});      // an L with steps
    // South of it.
    buildTheater(d, {474, 0, 52}, 1);
    buildShops(d, "Theater shops", {474, 0, 74}, 7, {0.90f, 0.72f, 0.60f}, -1, {.bend = -0.5f, .roof = static_cast<int>(Roof::Across), .high = 1.9f, .tiles = {0.34f, 0.12f, 0.08f}});
    buildMonument(d, {530, 0, 60});
    shape(ShapeSpec{.name = "Union tower", .plan = gridShape(3, 3, {5.6f, 5.0f}, [](int i, int j) { return i == 1 || j == 1; }), .levels = 8, .level = 6.2f, .skin = Skin::Stone, .paint = {0.58f, 0.56f, 0.52f}, .frame = {0.14f, 0.30f, 0.26f}, .top = Top::Pyramid, .there = [](int c, int l) { return c == 2 || l < 6; }, .lift = 2}, {576, 0, 52});      // a cross under a steep roof
    shape(ShapeSpec{.name = "Union garage", .plan = ringShape(9, 3.6f, 8.6f), .levels = 3, .level = 3.1f, .skin = Skin::Barrier, .paint = {0.62f, 0.66f, 0.70f}}, {595, 0, 72});      // round
    buildFoodHall(d, {642, 0, 51}, 1);
    buildShops(d, "Market shops", {642, 0, 74}, 7, {1.0f, 0.90f, 0.80f}, -1, {.shift = 1.0f, .less = {1, 0}, .roof = static_cast<int>(Roof::Barrels), .high = 1.6f, .tiles = {0.16f, 0.34f, 0.28f}});
    ObjectId bell = kNoObject;
    buildChurch(d, {694, 0, 56}, bell, "City church");
    // The north.
    buildMuseum(d, {474, 0, -57}, -1);
    buildFlats(d, "Lark flats", {519, 0, -64}, 4, 6, {0.52f, 0.40f, 0.20f}, -1, {.less = {3, 2, 0, 1}, .roof = static_cast<int>(Roof::Butterfly), .high = 1.2f, .tiles = {0.42f, 0.34f, 0.22f}});
    buildFlats(d, "Finch flats", {541, 0, -64}, 4, 6, {0.24f, 0.40f, 0.46f}, -1, {.bend = -0.45f, .roof = static_cast<int>(Roof::Vault), .high = 2.0f, .tiles = {0.26f, 0.38f, 0.42f}});
    buildFlats(d, "Heron flats", {530, 0, -42}, 6, 4, {0.56f, 0.30f, 0.20f}, -1, {.shift = 1.4f, .less = {0, 0, 1}, .roof = static_cast<int>(Roof::Gable), .high = 2.6f, .tiles = {0.36f, 0.13f, 0.08f}});
    const glm::vec3 bricks[] = {{1, 0.95f, 0.9f}, {0.85f, 0.75f, 0.68f}, {1.1f, 0.9f, 0.7f}, {0.8f, 0.8f, 0.82f}};
    const char* names[] = {"Maple house 1", "Maple house 2", "Maple house 3", "Maple house 4", "Maple house 5", "Maple house 6", "Maple house 7", "Maple house 8"};
    for (int i = 0; i < 8; ++i) buildBrickHouse(d, names[i], {(i < 4 ? 586.0f : 698.0f) + (i % 2 ? 11.0f : -11.0f), 0, i / 2 % 2 ? -41 : -65}, 6, 4, -1, bricks[(i * 3 + i / 4) % 4]);
    buildPoolHouse(d, {640, 0, -36}, -1);
    buildDivingTower(d, {653.6f, 0, -53});
    // Along the sea.
    buildFlats(d, "Pier flats", {364, 0, 124}, 7, 5, {0.30f, 0.44f, 0.52f}, 1, {.bend = 0.8f, .less = {3, 2, 1, 0, 1, 2, 3}, .roof = static_cast<int>(Roof::Barrels), .high = 1.3f, .tiles = {0.60f, 0.64f, 0.66f}});
    buildWarehouse(d, {424, 0, 112}, "Bus depot");
    shape(ShapeSpec{.name = "Seaview tower 1", .plan = ringShape(8, 2.8f, 6.0f), .levels = 9, .level = 3.1f, .skin = Skin::Banded, .paint = {0.62f, 0.58f, 0.50f}, .top = Top::Garden, .twist = 0.018f}, {463, 0, 106});      // eight sides, turning
    shape(ShapeSpec{.name = "Seaview tower 2", .plan = gridShape(3, 3, {4.0f, 4.0f}, [](int i, int j) { return i + j > 0 && i + j < 4; }), .levels = 8, .level = 3.1f, .skin = Skin::Banded, .paint = {0.50f, 0.58f, 0.60f}, .frame = {0.36f, 0.12f, 0.08f}, .top = Top::Slope, .yaw = 0.7854f, .there = [](int c, int l) { return l < 8 - c || c == 1; }, .lift = 1}, {485, 0, 126});      // on its corner, with steps
    shape(ShapeSpec{.name = "Beach hotel", .plan = arcShape(7, 2, 4.6f, 4.4f, 1.1f), .levels = 5, .level = 3.1f, .skin = Skin::Glass, .paint = {0.12f, 0.32f, 0.38f}, .frame = {0.70f, 0.70f, 0.68f}, .top = Top::Garden, .there = [](int c, int l) { const int i = c / 2; return l < 5 - std::abs(i - 3); }, .lift = 7, .beds = true}, {586, 0, 108});      // a crescent, lower to its ends
    buildFlats(d, "Gull flats", {586, 0, 129}, 8, 3, {0.66f, 0.62f, 0.50f}, 1, {.bend = 1.1f, .shift = 0.9f, .roof = static_cast<int>(Roof::Hip), .high = 1.8f, .tiles = {0.20f, 0.32f, 0.36f}});
    buildShops(d, "Seaside shops", {642, 0, 104}, 7, {0.80f, 0.86f, 0.90f}, 1, {.bend = 0.7f, .less = {0, 1, 0}, .roof = static_cast<int>(Roof::Gable), .high = 2.0f, .tiles = {0.18f, 0.36f, 0.48f}});
    buildPetrolStation(d, {642, 0, 122}, -1, 1);
    shape(ShapeSpec{.name = "Harbour view", .plan = gridShape(3, 3, {5, 5}, [](int i, int j) { return i != 1 || j != 0; }), .levels = 7, .level = 6.2f, .skin = Skin::Bare, .paint = {}, .there = [](int c, int l) { return l < 7 - c / 2; }, .lift = 1}, {690, 0, 112});
    buildTowerCrane(d, {706, 0, 112});

    auto trees = [&](const char* name, std::initializer_list<glm::vec2> spots) {
        d.site(name, {spots.begin()->x, 0, spots.begin()->y}, true);
        int n = 0;
        for (glm::vec2 s : spots) { addTree(d, {s.x, 0, s.y}, 1.05f + 0.22f * f((n * 3) % 4), n); ++n; }
    };
    trees("Central gardens", {{513, 42}, {524, 44}, {538, 43}, {548, 47}, {512, 58}, {549, 60}, {513, 75}, {523, 78}, {537, 76}, {547, 74}});
    trees("Maple street", {{586, -52}, {568, -53}, {604, -54}, {698, -53}, {681, -52}, {715, -54}, {586, -36}, {698, -70}});
    trees("Seaside park", {{512, 98}, {549, 99}, {512, 117}, {550, 116}, {514, 135}, {530, 134}, {547, 133}, {530, 97}});
    trees("East trees", {{457, -36}, {491, -36}, {457, 24}, {491, 24}, {512, 22}, {548, 22}, {512, -12}, {548, -12}, {680, 74}, {698, 76}, {714, 72}, {712, 44}, {681, 42}, {670, -76}, {350, 112}, {380, 134}, {350, 135}});
    d.site("Billboards", {612, 0, 44}, true);
    addBillboard(d, {618, 0, 24}, -1, {0.05f, 0.30f, 0.45f});
    addBillboard(d, {458, 0, 40}, 1, {0.62f, 0.20f, 0.04f});
    // The basketball courts of the park, and what lies about by the pool.
    for (float x : {521.0f, 540.0f}) {
        line({x, 0.035f, 116}, {14, 0.03f, 24}, {0.30f, 0.13f, 0.07f});
        for (float z : {104.4f, 116.0f, 127.6f}) line({x, 0.055f, z}, {13.4f, 0.03f, 0.10f});
        for (float o : {-6.7f, 6.7f}) line({x + o, 0.055f, 116}, {0.10f, 0.03f, 23.2f});
        d.site("Hoops", {x, 0, 116}, true);
        for (float e : {-1.0f, 1.0f}) {
            Kit k{d, {x, 0, 116}};
            k.footing({0, 0, e * 12.6f}, {0.8f, 0.6f, 0.8f}, 0.06f);
            k.bar("Post", {0, 1.86f, e * 12.6f}, {0.18f, 3.6f, 0.18f}, kGrey);
            k.painted("Board", {0, 3.2f, e * 12.45f}, {1.8f, 1.1f, 0.10f}, M::Wood, kWhite);
            k.bar("Hoop", {0, 2.9f, e * 12.10f}, {0.5f, 0.06f, 0.6f}, {0.80f, 0.20f, 0.02f});
        }
        ObjectDesc o;
        o.name = "Basketball";
        o.shape = ShapeKind::Sphere;
        o.size = glm::vec3(0.26f);
        o.mat = M::Rubber;
        o.fill = 0.06f;
        o.tint = {1.6f, 0.60f, 0.20f};
        o.at.pos = {x + 1.2f, 0.17f, 113};
        physics_.add(o);
    }
    for (int i = 0; i < 9; ++i) {                            // deck chairs around the water
        ObjectDesc o;
        o.name = "Deck chair";
        o.size = {0.62f, 0.30f, 1.8f};
        o.mat = M::Wood;
        o.fill = 0.2f;
        o.surface = kPaint;
        o.tint = i % 2 ? glm::vec3(0.85f, 0.80f, 0.70f) : glm::vec3(0.10f, 0.42f, 0.62f);
        o.at.pos = {627.0f + 2.6f * f(i), 0.155f, -63};
        physics_.add(o);
    }
    for (int i = 0; i < 4; ++i) {                            // benches by the pond
        const glm::vec3 at(i % 2 ? 543.0f : 517.0f, 0.02f, i < 2 ? 55.0f : 65.0f);
        for (float z : {-0.7f, 0.7f}) loose(0, M::Stone, at + glm::vec3(0, 0.182f, z), 0, 0.6f);
        loose(3, M::Wood, at + glm::vec3(0, 0.363f + 0.027f, 0));
    }
    for (int i = 0; i < 4; ++i) pallet({420.0f + 2.4f * f(i), 0, 124}, i % 3);
    places_.insert(places_.end(), {{"East City", {452, 0.2f, 34}, -1.5708f, 0.14f}, {"Expanse tower", {512, 0.2f, 37}, -0.55f, 0.55f}, {"Museum", {474, 0.2f, -30}, 0, 0.06f}, {"Theater", {484, 0.2f, 31}, 2.75f, 0.10f}, {"Casino", {600, 0.2f, 37}, 0.55f, 0.16f},
                                   {"Swimming pool", {624, 0.2f, -64}, -2.5f, -0.06f}, {"Central gardens", {518, 0.2f, 46}, -2.6f, 0.06f}, {"Food hall", {655, 0.2f, 32}, 2.7f, 0.08f}, {"City church", {684, 0.2f, 40}, -2.6f, 0.14f}, {"Seaside park", {530, 0.2f, 102}, 3.14f, 0.0f}});
}
} // namespace fr
