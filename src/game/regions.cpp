// The regions around the city: Harbor Bay south of it, with real water, and Green Valley north of it.
// Two avenues of the city run on into both of them.
#include "game/shapes.h"
#include "game/city_buildings.h"
#include "game/district.h"
#include "physics/land.h"
#include "game/garage.h"
#include "game/region_buildings.h"
#include "game/structures.h"
#include <algorithm>
#include <cmath>
#include <functional>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt), kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth), kWater = static_cast<int>(Surface::Water);
constexpr float kWest = 96, kEast = 342, kQuay = 164, kSea = -1.6f, kBed = -9;     // Harbor Bay: the edge of the quay, the water and the bottom of the sea
constexpr float kNorth = -290, kBrook0 = -206, kBrook1 = -196, kBrook = -0.9f, kBrookBed = -2.6f;   // Green Valley, with a brook across it
constexpr glm::vec3 kGrass(0, 0, 1), kLeaves(0.40f, 0.60f, 0.20f), kTrack(0.95f, 0.78f, 0.55f), kSoil(0.62f, 0.44f, 0.30f), kConcrete(0.80f, 0.79f, 0.76f);
constexpr float kAvenue[] = {166, 278};
float f(int i) { return static_cast<float>(i); }
}

// Cuts a rectangle along the given lines and gives every piece the ground that `use` asks for. A height below -90 leaves a hole.
void District::pave(std::vector<float> xs, std::vector<float> zs, const std::function<Soil(float, float)>& use) {
    std::sort(xs.begin(), xs.end());
    std::sort(zs.begin(), zs.end());
    for (size_t j = 0; j + 1 < zs.size(); ++j) for (size_t i = 0; i + 1 < xs.size();) {
        if (zs[j + 1] - zs[j] < 0.01f) break;
        const float z = (zs[j] + zs[j + 1]) * 0.5f;
        const Soil s = use((xs[i] + xs[i + 1]) * 0.5f, z);
        size_t e = i + 1;
        while (e + 1 < xs.size() && use((xs[e] + xs[e + 1]) * 0.5f, z) == s) ++e;
        const float w = xs[e] - xs[i];
        if (s.top > -90 && w > 0.01f) fixed("Ground", {xs[i] + w * 0.5f, s.top - 0.5f, z}, {w, 1, zs[j + 1] - zs[j]}, s.surface == kDirt ? M::Stone : M::Concrete, s.surface, s.tint);
        i = e;
    }
}

void District::sea(glm::vec2 lo, glm::vec2 hi, float level) {
    DrawItem d;
    d.pos = {(lo.x + hi.x) * 0.5f, level - 0.05f, (lo.y + hi.y) * 0.5f};
    d.size = {hi.x - lo.x, 0.1f, hi.y - lo.y};
    d.surface = kWater;
    d.glass = true;
    d.tint = {0.02f, 0.07f, 0.08f};
    paint_.push_back(d);
}

// ---------------------------------------------------------------- Harbor Bay

void District::harbour() {
    Destruction& d = destruction_;
    const Soil road{0, kAsphalt, glm::vec3(0.62f)}, quay{0, -1, kConcrete}, none{-99, 0, {}};
    pave({kWest, 100, 108, 162, 170, 274, 282, 332, kEast}, {94, 98, 106, 154, kQuay}, [&](float x, float z) {
        if (z > 154 && x > 100 && x < 108) return none;                                   // the slipway
        return (z > 98 && z < 106) || std::abs(x - 166) < 4 || std::abs(x - 278) < 4 ? road : quay;
    });
    for (float a : kAvenue) roads_.push_back({{a - 4, 94}, {a + 4, kQuay}});
    roads_.push_back({{kWest, 98}, {kEast, 106}});
    for (float x = kWest + 4; x < kEast; x += 7) if (std::abs(x - 166) > 6 && std::abs(x - 278) > 6) line({x, 0.012f, 102}, {2.8f, 0.03f, 0.14f});
    // The sea, its bottom, the wall of the quay, and a way out for cars and people.
    fixed("Seabed", {(kWest + kEast) * 0.5f, kBed - 0.5f, 227}, {kEast - kWest, 1, 130}, M::Stone, kDirt, {0.55f, 0.52f, 0.42f});
    for (auto [a, b] : {std::pair{kWest, 100.0f}, {108.0f, kEast}}) fixed("Quay wall", {(a + b) * 0.5f, kBed * 0.5f - 0.5f, kQuay - 1}, {b - a, -kBed - 1, 2}, M::Concrete, -1, glm::vec3(0.62f));
    for (float x : {99.6f, 108.4f}) fixed("Quay wall", {x, kBed * 0.5f - 0.5f, 159}, {0.8f, -kBed - 1, 10}, M::Concrete, -1, glm::vec3(0.62f));
    const float slope = std::atan2(9.0f, 40.0f), run = std::sqrt(9.0f * 9 + 40 * 40);
    fixed("Slipway", {104, -4.5f - 0.5f * std::cos(slope), 174 - 0.5f * std::sin(slope)}, {8, 1, run}, M::Concrete, -1, glm::vec3(0.70f), glm::angleAxis(slope, glm::vec3(1, 0, 0)));
    for (float x : {100.0f, 108.0f}) fixed("Slipway", {x, -4.0f, 178}, {0.5f, 10, 24}, M::Concrete, -1, glm::vec3(0.62f));
    // In four pieces, because a tsunami replaces the one in the middle: from the middle of its first squares to that of its last.
    const glm::vec2 lo = land::kBayLo + land::kBaySquare * 0.5f, hi = land::kBayLo + land::kBaySquare * (glm::vec2(land::kBay) - 0.5f);
    sea({lo.x, kQuay - 12}, hi, kSea);
    bay_ = paint_.back();
    paint_.pop_back();
    sea({-900, kQuay - 12}, {lo.x, 1300}, kSea);
    sea({hi.x, kQuay - 12}, {1400, 1300}, kSea);
    sea({lo.x, hi.y}, {hi.x, 1300}, kSea);
    pools_.push_back({{kWest, 154}, {kEast, 292}, kSea});
    for (int i = 0; i < 22; ++i) {                           // bollards and old tyres along the edge
        const float x = 112 + 10.4f * f(i);
        if (x < kEast - 8) fixed("Bollard", {x, 0.25f, kQuay - 0.6f}, {0.4f, 0.5f, 0.4f}, M::Steel, kPaint, {0.75f, 0.50f, 0.04f});
    }
    // The mole with the lighthouse at its end, and the breakwater that closes the harbour.
    fixed("Mole", {337, (0.4f + kBed) * 0.5f, 215}, {10, 0.4f - kBed, 102}, M::Concrete, -1, glm::vec3(0.72f));
    fixed("Mole", {337, 0.1f, 163}, {10, 0.4f, 3}, M::Concrete, -1, glm::vec3(0.72f));
    fixed("Breakwater", {(kWest + kEast) * 0.5f, -3.6f, 291}, {kEast - kWest, 10.8f, 3}, M::Stone, -1, glm::vec3(0.9f));
    fixed("Breakwater", {kEast - 1.5f, -3.6f, 278}, {3, 10.8f, 24}, M::Stone, -1, glm::vec3(0.9f));
    for (auto [a, b] : {std::pair{165.0f, 232.0f}, {256.0f, 291.0f}}) fixed("Breakwater", {kWest + 1.5f, -3.6f, (a + b) * 0.5f}, {3, 10.8f, b - a}, M::Stone, -1, glm::vec3(0.9f));
    for (int i = 0; i < 40; ++i) {                           // boulders on top of it
        ObjectDesc o;
        o.name = "Boulder";
        o.shape = ShapeKind::Rock;
        o.size = glm::vec3(2.4f + 0.5f * f(i * 7 % 4));
        o.mat = M::Stone;
        o.dynamic = false;
        const bool west = i >= 28;
        if (west && i >= 33 && i <= 36) continue;            // the gap for boats
        o.at = {west ? glm::vec3(kWest + 1.2f, 1.6f, 176 + 9.5f * f(i - 28)) : glm::vec3(102 + 8.7f * f(i), 1.6f, 291), glm::angleAxis(f(i) * 1.3f, glm::normalize(glm::vec3(1, 2, f(i % 3))))};
        physics_.add(o);
    }
    auto wall = [&](glm::vec3 at, glm::vec3 size) { fixed("Harbour wall", at, size, M::Concrete, -1, glm::vec3(0.85f)); };
    fixed("Quay wall", {kWest + 0.6f, kBed * 0.5f - 0.5f, 141}, {1.2f, -kBed - 1, 46}, M::Concrete, -1, glm::vec3(0.62f));       // above the beach
    wall({kWest, 0.6f, 151}, {0.4f, 1.2f, 26});              // open where the track to the beach begins
    wall({kEast, 0.6f, 137}, {0.4f, 1.2f, 54});
    // Along the beach the bay goes on. Boats get there through a gap in the breakwater.
    pools_.push_back({{land::kCoastLo.x, 154}, {kWest, 292}, kSea});
    fixed("Breakwater", {6, -3.6f, 291}, {180, 10.8f, 3}, M::Stone, -1, glm::vec3(0.9f));
    fixed("Breakwater", {land::kCoastLo.x + 1, -3.0f, 222}, {3, 12, 138}, M::Stone, -1, glm::vec3(0.9f));

    buildWarehouse(d, {126, 0, 122}, "North shed");
    buildWarehouse(d, {126, 0, 145}, "South shed");
    buildShape(d, ShapeSpec{.name = "Harbour office", .plan = stadiumShape(2, 4.4f, 8.8f, 3), .levels = 3, .level = 3.6f, .skin = Skin::Banded, .paint = {0.10f, 0.30f, 0.42f}, .frame = {0.12f, 0.14f, 0.16f}, .top = Top::Mast, .lift = 0, .mast = 8}, {304, 0, 121});      // round at both ends, like a ship
    buildQuayCrane(d, "West quay crane", {206, 0, 155});
    buildQuayCrane(d, "East quay crane", {240, 0, 155});
    buildLighthouse(d, {337, 0.4f, 259});
    d.site("Fuel depot", {318, 0, 148});
    for (glm::vec2 p : {glm::vec2(312, 143), {322, 143}, {317, 153}}) buildFuelTank(d, {p.x, 0, p.y});
    buildPier(d, {150, 0, kQuay}, 40, kBed);
    ship_ = buildFreighter(d, {226, kSea, 172.6f}, kBed);
    {
        ObjectDesc o;                                        // the way on board
        o.name = "Gangway";
        o.size = {1.5f, 0.12f, 5.4f};
        o.mat = M::Wood;
        const float rise = 0.40f;
        o.at = {{220, 1.02f, 165.15f}, glm::angleAxis(-rise, glm::vec3(1, 0, 0))};
        physics_.add(o);
    }
    line({226, 0.012f, 147.5f}, {92, 0.02f, 0.2f}, {0.75f, 0.50f, 0.05f});
    line({226, 0.012f, 162.6f}, {92, 0.02f, 0.2f}, {0.75f, 0.50f, 0.05f});

    // Containers: in the yard, and on board.
    const glm::vec3 paints[] = {{0.10f, 0.28f, 0.45f}, {0.62f, 0.18f, 0.08f}, {0.16f, 0.36f, 0.22f}, {0.70f, 0.50f, 0.10f}, {0.45f, 0.10f, 0.08f}, {0.55f, 0.57f, 0.58f}, {0.55f, 0.30f, 0.08f}, {0.14f, 0.30f, 0.32f}};
    int n = 0;
    auto box = [&](glm::vec3 at) {
        ObjectDesc o;
        o.name = "Container";
        o.size = {12.2f, 2.598f, 2.44f};
        o.mat = M::Steel;
        o.fill = 0.006f;                                     // empty, 3.6 tonnes
        o.buoy = 0.95f;
        o.surface = static_cast<int>(Surface::PaintedMetal);
        o.tint = paints[(n * 5 + n / 8) % 8];
        o.at.pos = at;
        physics_.add(o);
        ++n;
    };
    for (int c = 0; c < 5; ++c) for (int r = 0; r < 6; ++r) for (int h = 0; h < 1 + (c * 3 + r * 5 + c * r) % 3; ++h)
        box({190 + 18.0f * f(c), 1.301f + 2.60f * f(h), 113 + 2.7f * f(r) + (r > 2 ? 11.0f : 0.0f)});
    for (int c = 0; c < 2; ++c) for (int r = 0; r < 3; ++r) for (int h = 0; h < 1 + (c + r) % 2; ++h) box({219 + 14.0f * f(c), kSea + 3.52f + 1.301f + 2.60f * f(h), 172.6f + 2.7f * f(r - 1)});
    // Boats, buoys and what else lies about.
    const float afloat = kSea - 0.30f;
    d.site("Boats", {150, 0, 180}, true);
    addCar(d, {153.3f, afloat, 172}, false, {0.10f, 0.32f, 0.50f}, VehicleKind::Boat);
    addCar(d, {146.7f, afloat, 175}, false, {0.60f, 0.10f, 0.06f}, VehicleKind::Boat);
    addCar(d, {163.0f, afloat, 178}, false, {0.80f, 0.78f, 0.70f}, VehicleKind::Boat);
    addCar(d, {326.0f, afloat, 200}, false, {0.12f, 0.36f, 0.22f}, VehicleKind::Boat);
    for (int i = 0; i < 6; ++i) {
        ObjectDesc o;
        o.name = "Buoy";
        o.shape = ShapeKind::Sphere;
        o.size = glm::vec3(1.1f);
        o.mat = M::Plastic;
        o.fill = 0.25f;
        o.buoy = 1;
        o.surface = kPaint;
        o.tint = i % 2 ? glm::vec3(0.75f, 0.08f, 0.04f) : glm::vec3(0.08f, 0.45f, 0.16f);
        o.at.pos = {180 + 26 * f(i % 3), kSea - 0.02f, 214 + 30 * f(i / 3)};
        physics_.add(o);
    }
    for (int i = 0; i < 5; ++i) pallet({117.0f + 2.1f * f(i), 0.15f, 119}, i % 3);
    for (int i = 0; i < 4; ++i) pallet({118.0f + 2.4f * f(i), 0.15f, 142}, i == 2 ? 1 : 0);
    for (int i = 0; i < 4; ++i) pallet({178.0f, 0, 114 + 3.0f * f(i)}, i % 3);
    for (int i = 0; i < 4; ++i) drum({307.0f + 0.8f * f(i), 0.452f, 137}, true, {0.62f, 0.05f, 0.03f});
    d.site("Street", {220, 0, 102}, true);
    for (int i = 0; i < 9; ++i) if (std::abs(108 + 26 * f(i) - 166) > 6 && std::abs(108 + 26 * f(i) - 278) > 6) addStreetLight(d, {108 + 26 * f(i), 0, 107}, {0, 0, -1});
    d.site("Cars", {290, 0, 112}, true);
    addCar(d, {290, 0.002f, 116}, false, {0.36f, 0.38f, 0.40f});
    addCar(d, {293.5f, 0.002f, 116}, false, {0.75f, 0.45f, 0.04f});
}

// ---------------------------------------------------------------- Green Valley

void District::valley() {
    Destruction& d = destruction_;
    const Soil grass{0, kWild, kGrass}, track{0, kDirt, kTrack}, soil{0, kDirt, kSoil}, bed{kBrookBed, kDirt, {0.60f, 0.55f, 0.42f}};
    pave({kWest, 162, 170, 206, 270, 274, 282, kEast}, {kNorth, -236, -230, kBrook0, kBrook1, -154, -148, -142, -92, -80}, [&](float x, float z) {
        if (z > kBrook0 && z < kBrook1) return bed;
        if (std::abs(x - 166) < 4 || std::abs(x - 278) < 4 || std::abs(z + 151) < 3 || (std::abs(z + 233) < 3 && x > 162)) return track;
        return x > 206 && x < 270 && z > -142 && z < -92 ? soil : grass;
    });
    for (float a : kAvenue) roads_.push_back({{a - 4, kNorth}, {a + 4, -80}});
    roads_.push_back({{kWest, -154}, {kEast, -148}});
    roads_.push_back({{162, -236}, {kEast, -230}});
    for (float z : {kBrook0, kBrook1}) fixed("Bank", {(kWest + kEast) * 0.5f, kBrookBed * 0.5f - 0.25f, z + (z == kBrook0 ? -0.5f : 0.5f)}, {kEast - kWest, -kBrookBed - 0.5f, 1}, M::Stone, kDirt, kSoil);
    for (float x : {130.0f, 222.0f, 316.0f}) for (float s : {-1.0f, 1.0f})             // ways out of the brook
        fixed("Bank", {x, -1.35f, -201 + s * 3.0f}, {8, 0.6f, 5.6f}, M::Stone, kDirt, kSoil, glm::angleAxis(-s * 0.47f, glm::vec3(1, 0, 0)));
    sea({kWest, kBrook0}, {kEast, kBrook1}, kBrook);
    pools_.push_back({{kWest, kBrook0}, {kEast, kBrook1}, kBrook});
    // Hedges around the valley and hills behind them.
    auto hedge = [&](glm::vec3 at, glm::vec3 size) { fixed("Hedge", at, size, M::Stone, static_cast<int>(Surface::Leaves), {0.09f, 0.17f, 0.05f}); };
    for (auto [a, b] : {std::pair{kWest - 1, 161.0f}, {171.0f, kEast}}) hedge({(a + b) * 0.5f, 1.4f, kNorth}, {b - a, 2.8f, 1.6f});      // the western avenue goes on to the military base
    hedge({kEast, 0, -185}, {1.6f, 5.6f, 210});
    for (auto [a, b] : {std::pair{-286.0f, -262.0f}, {-240.0f, -224.0f}, {-190.0f, -172.0f}, {-138.0f, -118.0f}}) hedge({kWest, 0, (a + b) * 0.5f}, {1.4f, 2.6f, b - a});      // gaps lead into the dry hills
    const struct { float x, z, wide, tall; } hills[] = {{100, -572, 170, 60}, {200, -590, 210, 84}, {310, -575, 190, 66}, {430, -572, 170, 58}, {-40, -576, 180, 58}, {-190, -590, 210, 72}, {-330, -584, 190, 60}, {560, -470, 200, 74}, {600, -384, 220, 62}, {792, -376, 170, 60},
                                                                  {826, -200, 180, 58}, {842, -96, 200, 78}, {850, 30, 210, 64}, {836, 128, 180, 46}};      // the last four: east of the city
    for (const auto& h : hills) {
        DrawItem o;
        o.mesh = MeshId::Sphere;
        o.pos = {h.x, -4, h.z};
        o.size = {h.wide, h.tall, h.wide * 0.62f};
        o.surface = kWild;
        o.tint = {0, 0, 2};                                    // woods and meadows
        paint_.push_back(o);
    }

    // The farm.
    buildBarn(d, {116, 0, -102}, "Hay barn");
    buildBarn(d, {116, 0, -120}, "Old barn");
    buildBrickHouse(d, "Farmhouse", {146, 0, -98}, 6, 4, -1, {1.1f, 0.95f, 0.85f});
    buildSilo(d, "West silo", {132, 0, -112});
    buildSilo(d, "East silo", {138, 0, -112});
    mill_.axle = buildWindmill(d, {146, 0, -132});
    mill_.at = physics_.get(mill_.axle)->curr.pos;
    buildGreenhouse(d, "Greenhouse 1", {190, 0, -102});
    buildGreenhouse(d, "Greenhouse 2", {190, 0, -116});
    for (int r = 0; r < 12; ++r) line({238, 0.06f, -96 - 3.8f * f(r)}, {60, 0.16f, 1.5f}, {0.20f, 0.13f, 0.08f});        // furrows
    d.site("Fences", {238, 0, -92}, true);
    addFence(d, {204, 0, -90}, {272, 0, -90});
    addFence(d, {204, 0, -144}, {272, 0, -144});
    d.site("Fences", {130, 0, -156}, true);
    addFence(d, {100, 0, -157}, {158, 0, -157});
    addFence(d, {100, 0, -190}, {158, 0, -190});
    auto crop = [&](const char* name, ShapeKind k, glm::vec3 at, glm::vec3 size, M m, float fill, Surface s, glm::vec3 tint, glm::quat rot = {1, 0, 0, 0}) {
        ObjectDesc o;
        o.name = name; o.shape = k; o.size = size; o.mat = m; o.fill = fill; o.surface = static_cast<int>(s); o.tint = tint; o.at = {at, rot};
        physics_.add(o);
    };
    const glm::vec3 straw(0.78f, 0.60f, 0.22f);
    const glm::quat side = glm::angleAxis(1.5707963f, glm::vec3(0, 0, 1));
    for (int i = 0; i < 14; ++i) crop("Hay bale", ShapeKind::Cylinder, {106 + 11.0f * f(i % 5) + 3.0f * f(i / 5), 0.76f, -163 - 9.0f * f(i / 5)}, {1.5f, 1.3f, 1.5f}, M::Wood, 0.25f, Surface::Fabric, straw, glm::angleAxis(0.7f * f(i), glm::vec3(0, 1, 0)) * side);
    for (int i = 0; i < 9; ++i) crop("Hay bale", ShapeKind::Box, {114.0f + 1.25f * f(i % 3), 0.15f + 0.31f + 0.61f * f(i / 3), -103.6f}, {1.2f, 0.6f, 0.8f}, M::Wood, 0.25f, Surface::Fabric, straw);
    for (int i = 0; i < 16; ++i) crop("Pumpkin", ShapeKind::Sphere, {212 + 7.0f * f(i % 8), 0.42f, -98.0f - 7.6f * f(i / 8)}, glm::vec3(0.55f + 0.05f * f(i % 3)), M::Wood, 0.6f, Surface::PaintedSmooth, {0.85f, 0.30f, 0.03f});
    // Logs behind two stakes: knock those out and they roll.
    for (int r = 0; r < 4; ++r) for (int i = 0; i < 6 - r; ++i) crop("Log", ShapeKind::Cylinder, {190 + 0.62f * (f(i) + 0.5f * f(r)), 0.31f + 0.535f * f(r), -172}, {0.6f, 5, 0.6f}, M::Wood, 1, Surface::Wood, {0.62f, 0.44f, 0.30f}, glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0)));
    d.site("Stakes", {190, 0, -172}, true);
    for (float x : {189.57f, 193.53f}) for (float z : {-1.6f, 1.6f}) { Destruction& q = d; ObjectDesc o; o.name = "Stake"; o.size = {0.22f, 2.0f, 0.22f}; o.mat = M::Wood; o.at.pos = {x, 0.6f, -172 + z}; q.part(o, true); }

    // The village beyond the brook.
    buildTimberBridge(d, {166, 0, -201}, 12, kBrookBed);
    buildStoneBridge(d, {278, 0, -201}, 12, kBrookBed);
    buildChurch(d, {306, 0, -256}, bell_);
    ring_ = control({301, 0, -262.5f});
    const glm::vec3 bricks[] = {{1, 0.95f, 0.9f}, {0.85f, 0.75f, 0.68f}, {1.1f, 0.9f, 0.7f}};
    buildBrickHouse(d, "Bakery", {298, 0, -220}, 6, 4, -1, bricks[0]);
    buildBrickHouse(d, "Village shop", {316, 0, -220}, 6, 4, -1, bricks[1]);
    buildBrickHouse(d, "Village inn", {260, 0, -246}, 8, 5, 1, bricks[2]);
    buildBrickHouse(d, "Cottage", {258, 0, -222}, 4, 4, -1, bricks[1]);
    buildBrickHouse(d, "Orchard house", {318, 0, -128}, 6, 4, -1, bricks[0]);
    d.site("Well", {288, 0, -240}, true);
    addWell(d, {288, 0, -241});
    buildCabin(d, {128, 0, -262});

    // Forest, orchard, and trees along the roads.
    int n = 0;
    for (int r = 0; r < 6; ++r) {
        d.site("Forest", {130, 0, -216 - 12.0f * f(r)}, true);
        for (int i = 0; i < 11; ++i) {
            const float x = 102 + 11.8f * f(i) + 4.5f * f((i * 7 + r * 3) % 4) - 6, z = -214 - 12.5f * f(r) - 2.2f * f((i * 5 + r) % 4);
            if (std::abs(x - 166) < 7 || std::abs(z + 233) < 5 || std::abs(x - 128) + std::abs(z + 262) < 13 || x > 238 || x < kWest + 3) continue;
            addPine(d, {x, 0, z}, 1.35f + 0.28f * f((n * 5) % 4));
            ++n;
        }
    }
    d.site("Orchard", {312, 0, -105}, true);
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 6; ++i) addTree(d, {292 + 8.5f * f(i), 0, -92 - 9.0f * f(r)}, 0.95f, r + i);
    d.site("Roadside trees", {172, 0, -160}, true);
    for (int i = 0; i < 5; ++i) { addTree(d, {173, 0, -160 - 8.0f * f(i)}, 1.3f, i); addTree(d, {285, 0, -160 - 8.0f * f(i)}, 1.3f, i + 1); }
    d.site("Cars", {290, 0, -214}, true);
    addCar(d, {286, 0.002f, -226}, false, {0.16f, 0.30f, 0.20f});
    addCar(d, {156, 0.002f, -104}, false, {0.50f, 0.03f, 0.03f});
}

// ---------------------------------------------------------------- what moves, and what there is to find

const std::vector<glm::vec3>& District::finds() {
    auto hill = [](float x, float z) { return glm::vec3(x, land::height({x, z}) + 1.0f, z); };
    static const std::vector<glm::vec3> list{
        {338.5f, 0.9f, 250}, {126, 1.6f, 151.6f}, {207, kSea + 4.1f, 172.6f}, {150, -8.4f, 200}, {198, 0.6f, 121.5f},        // Harbor Bay
        {128, 0.8f, -262}, {116, 0.8f, -121}, {166, -2.0f, -203}, {316.8f, 0.8f, -251}, {186, 0.7f, -116},                   // Green Valley
        {178, 5.6f, 32}, {57, 0.8f, 4}, {418, 0.6f, -52}, {195.5f, 0.8f, 66.5f}, {8, 0.6f, 60},                              // city and district
        {474, 0.9f, -62}, {530, 0.7f, 14.5f}, {642, -1.0f, -52}, {698, 0.9f, 58}, {552, 0.8f, 134},                          // East City
        {-228, 20.6f, land::kDam}, {land::kRiver + 3.5f, -1.7f, 32}, {-187, 0.9f, -157}, {-298, 0.9f, 10}, hill(-204, -240)};       // Red Canyon
    return list;
}

const char* District::regionAt(glm::vec3 p) {
    if (p.z < kNorth && p.x > 96 && p.x < 452) return "Military Base";
    if (p.z < land::kVolcanoHi.y && p.x < 96) return "Fire Mountain";
    if (p.x < -84) return "Red Canyon";
    if (p.x < 96 && p.z < kDistrictLo.y) return "Dust Hills";
    if (p.x < 96 && p.z > kDistrictHi.y) return "Sunset Beach";
    if (p.z > kCityLo.y && (p.x > kCityHi.x || (p.x > kEast && p.z > kCityHi.y))) return "East City";
    if (p.x < kDistrictHi.x) return "Industrial District";
    return p.z > kCityHi.y ? "Harbor Bay" : p.z < kCityLo.y ? (p.x > 342 ? "Airport" : "Green Valley") : "Metro City";
}

void District::stepRegions() {
    constexpr float dt = Physics::kStep;
    if (mill_.axle != kNoObject) {
        if (destruction_.isStanding(mill_.axle)) mill_.turn = std::fmod(mill_.turn + mill_.speed * dt, 6.2831853f);
        else {                                               // the sails fall with it
            const glm::vec3 at = physics_.get(mill_.axle) ? physics_.get(mill_.axle)->curr.pos : mill_.at;
            mill_.axle = kNoObject;
            for (int i = 0; i < 4; ++i) {
                ObjectDesc o;
                o.name = "Mill sail";
                o.size = {1.1f, 4.6f, 0.10f};
                o.mat = M::Wood;
                o.fill = 0.5f;
                o.tint = {0.95f, 0.90f, 0.80f};
                const glm::quat q = glm::angleAxis(mill_.turn + 1.5707963f * f(i), glm::vec3(0, 0, 1));
                o.at = {at + q * glm::vec3(0, 2.9f, 0) - glm::vec3(0, 0, 0.6f), q};
                physics_.add(o);
            }
        }
    }
    if (radar_.axle != kNoObject) {
        if (destruction_.isStanding(radar_.axle)) radar_.turn = std::fmod(radar_.turn + 0.9f * dt, 6.2831853f);
        else {
            ObjectDesc o;
            o.name = "Radar dish";
            o.size = {6.0f, 2.2f, 0.30f};
            o.mat = M::Steel;
            o.fill = 0.12f;
            o.surface = kPaint;
            o.tint = {0.62f, 0.64f, 0.60f};
            o.at = {(physics_.get(radar_.axle) ? physics_.get(radar_.axle)->curr.pos : radar_.at) + glm::vec3(0, 2.0f, 0), glm::angleAxis(radar_.turn, glm::vec3(0, 1, 0))};
            radar_.axle = kNoObject;
            physics_.add(o);
        }
    }
    // Four holes below the water line and the freighter goes down.
    if (++tick_ % 20 == 0 && ship_.site >= 0 && !ship_.hull.empty()) {
        int holes = 0;
        for (ObjectId id : ship_.hull) holes += !destruction_.isStanding(id);
        if (holes >= 4) { destruction_.letGo(ship_.site); ship_.hull.clear(); news_ = "The freighter is going down"; }
    }
}

void District::moving(std::vector<DrawItem>& out) const {
    drawRadar(out);
    if (mill_.axle == kNoObject || !physics_.get(mill_.axle)) return;
    const glm::vec3 hub = physics_.objects()[mill_.axle].curr.pos - glm::vec3(0, 0, 0.55f);
    for (int i = 0; i < 4; ++i) {
        const glm::quat q = glm::angleAxis(mill_.turn + 1.5707963f * f(i), glm::vec3(0, 0, 1));
        DrawItem d;
        d.surface = static_cast<int>(Surface::Wood);
        d.rot = q;
        d.pos = hub + q * glm::vec3(0, 2.7f, 0);
        d.size = {0.16f, 5.4f, 0.12f};
        d.tint = {0.60f, 0.45f, 0.32f};
        out.push_back(d);
        d.pos = hub + q * glm::vec3(0.45f, 3.0f, 0);
        d.size = {0.9f, 4.4f, 0.05f};
        d.surface = static_cast<int>(Surface::Fabric);
        d.tint = {0.85f, 0.82f, 0.74f};
        out.push_back(d);
    }
}
} // namespace fr
