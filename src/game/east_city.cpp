// The new half of the city, east and south of the old one, down to the sea: twenty-two blocks between the same streets, which go on here,
// and one more along the water. The tallest tower of the world stands here.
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
    for (int i = 0; i < 6; ++i) for (int q = 0; q < 2; ++q) k.painted("Lamp", {(f(i) - 2.5f) * 6 * (i == 0 || i == 5 ? 0.985f : 1), kBase + 5.7f + 3.8f * (f(q) - 0.5f), -D * 0.5f - 0.38f}, {0.3f, 1.6f, 0.28f}, M::Plastic, {0.95f, 0.62f, 0.10f}, 1);
    canopy(k, {0, 0, -D * 0.5f - 3.2f}, 9, 4.4f, 3.2f, gold);
    furnish(d, at, inside);
}

void buildFoodHall(Destruction& d, glm::vec3 at, float front) {
    d.site("Food hall", at);
    Kit k{d, at, front, {1.0f, 0.86f, 0.70f}};
    std::vector<Furniture> inside;
    const float top = addBlock(k, {6, 3, 1, 6, 4.8f, {0.18f, 0.40f, 0.20f}, {0.12f, 0.30f, 0.16f}, kWhite, true, 1}, 3, &inside, Item::Shelf), L = 36, D = 18;
    parapet(k, L, D, top, 0.6f, {0.12f, 0.30f, 0.16f}, 6);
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
    parapet(k, 25, D, top, 0.5f, blue, 5);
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
    // Where the world ends: a wall along the sea, a hedge in the east.
    fixed("Sea wall", {(342 + kEastHi.x) * 0.5f, -1.0f, kEastHi.y}, {kEastHi.x - 342, 6.0f, 1.2f}, M::Stone, -1, glm::vec3(0.9f));
    fixed("Hedge", {kEastHi.x, 1.4f, (kEastLo.y + kEastHi.y) * 0.5f}, {1.6f, 2.8f, kEastHi.y - kEastLo.y}, M::Stone, static_cast<int>(Surface::Leaves), {0.09f, 0.17f, 0.05f});
    fixed("Hedge", {688, 1.4f, kEastLo.y}, {96, 2.8f, 1.6f}, M::Stone, static_cast<int>(Surface::Leaves), {0.09f, 0.17f, 0.05f});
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
    const glm::vec3 steel(0.12f, 0.14f, 0.16f);
    // The north side of the main street: the high towers.
    buildTower(d, {"Eastgate tower", 3, 3, 9, 6.5f, 6.2f, Tower::Stone, {0.46f, 0.36f, 0.30f}, {6}}, {474, 0, 8});
    buildTower(d, {"Expanse tower", 2, 2, 27, 8, 6.4f, Tower::Glass, {0.10f, 0.26f, 0.30f}, {}, 24}, {530, 0, 5});
    buildCasino(d, {586, 0, 12}, -1);
    buildTower(d, {"Casino hotel", 3, 2, 6, 6, 6.2f, Tower::Stone, {0.42f, 0.14f, 0.20f}, {}, 0, 1, true}, {586, 0, -9});
    buildTower(d, {"Prism tower", 2, 2, 16, 7.5f, 6.4f, Tower::Glass, {0.44f, 0.24f, 0.12f}, {}, 12}, {633, 0, 9});
    buildTower(d, {"Copper tower", 2, 2, 11, 7, 6.4f, Tower::Glass, {0.18f, 0.34f, 0.26f}, {}}, {654, 0, -8});
    buildFrameHouse(d, {"Office park west", 3, 2, 5, 5, 0.55f, Facade::Banded, steel, {0.52f, 0.52f, 0.50f}}, {688, 0, 12}, -1);
    buildFrameHouse(d, {"Office park east", 2, 3, 6, 5, 0.58f, Facade::Glass, steel, {0.10f, 0.20f, 0.22f}}, {709, 0, -4}, -1);
    // South of it.
    buildTheater(d, {474, 0, 52}, 1);
    buildShops(d, "Theater shops", {474, 0, 74}, 7, {0.90f, 0.72f, 0.60f}, -1);
    buildMonument(d, {530, 0, 60});
    buildTower(d, {"Union tower", 3, 2, 8, 6.2f, 6.2f, Tower::Stone, {0.58f, 0.56f, 0.52f}, {}}, {576, 0, 52});
    buildFrameHouse(d, {"Union garage", 4, 3, 3, 5, 0.45f, Facade::Barrier, {0.20f, 0.20f, 0.20f}, {0.62f, 0.66f, 0.70f}}, {595, 0, 72}, 1);
    buildFoodHall(d, {642, 0, 51}, 1);
    buildShops(d, "Market shops", {642, 0, 74}, 7, {1.0f, 0.90f, 0.80f}, -1);
    ObjectId bell = kNoObject;
    buildChurch(d, {694, 0, 56}, bell, "City church");
    // The north.
    buildMuseum(d, {474, 0, -57}, -1);
    buildFlats(d, "Lark flats", {519, 0, -64}, 4, 6, {0.52f, 0.40f, 0.20f}, -1);
    buildFlats(d, "Finch flats", {541, 0, -64}, 4, 6, {0.24f, 0.40f, 0.46f}, -1);
    buildFlats(d, "Heron flats", {530, 0, -42}, 6, 4, {0.56f, 0.30f, 0.20f}, -1);
    const glm::vec3 bricks[] = {{1, 0.95f, 0.9f}, {0.85f, 0.75f, 0.68f}, {1.1f, 0.9f, 0.7f}, {0.8f, 0.8f, 0.82f}};
    const char* names[] = {"Maple house 1", "Maple house 2", "Maple house 3", "Maple house 4", "Maple house 5", "Maple house 6", "Maple house 7", "Maple house 8"};
    for (int i = 0; i < 8; ++i) buildBrickHouse(d, names[i], {(i < 4 ? 586.0f : 698.0f) + (i % 2 ? 11.0f : -11.0f), 0, i / 2 % 2 ? -41 : -65}, 6, 4, -1, bricks[(i * 3 + i / 4) % 4]);
    buildPoolHouse(d, {640, 0, -36}, -1);
    buildDivingTower(d, {653.6f, 0, -53});
    // Along the sea.
    buildFlats(d, "Pier flats", {364, 0, 124}, 7, 5, {0.30f, 0.44f, 0.52f}, 1);
    buildWarehouse(d, {424, 0, 112}, "Bus depot");
    buildFrameHouse(d, {"Seaview tower 1", 2, 2, 9, 5, 0.72f, Facade::Banded, steel, {0.62f, 0.58f, 0.50f}}, {463, 0, 106}, 1);
    buildFrameHouse(d, {"Seaview tower 2", 2, 2, 7, 5, 0.66f, Facade::Banded, steel, {0.50f, 0.58f, 0.60f}}, {485, 0, 126}, 1);
    buildFrameHouse(d, {"Beach hotel", 6, 2, 4, 5, 0.50f, Facade::Glass, {0.70f, 0.70f, 0.68f}, {0.12f, 0.32f, 0.38f}}, {586, 0, 108}, 1);
    buildFlats(d, "Gull flats", {586, 0, 129}, 8, 3, {0.66f, 0.62f, 0.50f}, 1);
    buildShops(d, "Seaside shops", {642, 0, 104}, 7, {0.80f, 0.86f, 0.90f}, 1);
    buildPetrolStation(d, {642, 0, 122}, -1);
    buildTower(d, {"Harbour view", 2, 2, 7, 6.5f, 6.2f, Tower::Bare, {}, {}}, {690, 0, 112});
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
