// The two regions at the ends of the main street: Frost Peak in the east, a village under a mountain full of snow, and Red Canyon in the
// west, a town below a dam. The hills themselves are made in physics/land.cpp, what moves on them in slides.cpp.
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
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt), kSnow = static_cast<int>(Surface::Snow), kStrata = static_cast<int>(Surface::Strata), kPaint = static_cast<int>(Surface::PaintedSmooth), kWild = static_cast<int>(Surface::Wild);
constexpr glm::vec3 kSand(1, 0, 0), kWhite(1.0f);           // on open ground the tint is the least of sand, snow and grass
constexpr float kLiftZ = 104, kBottom = 566, kTop = 742;     // the ski lift
constexpr int kMasts = 7;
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
        d.tint = all[i].rock ? glm::vec3(which == land::Canyon ? 1.0f : which == land::Coast ? 0.80f : 0.62f) : tint;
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

// ---------------------------------------------------------------- Frost Peak

void District::frost() {
    Destruction& d = destruction_;
    hills(land::Peak, kSnow, static_cast<int>(Surface::Stone), kWhite);
    // From the end of the main street, between the high buildings.
    fixed("Ground", {468, -0.49f, 32}, {32, 1, 8}, M::Concrete, kAsphalt, glm::vec3(0.62f));
    street({452, 28}, {576, 36}, glm::vec3(0.80f));
    street({516, -56}, {524, 28}, glm::vec3(0.85f));
    street({516, 36}, {524, 128}, glm::vec3(0.85f));
    for (float z : {land::kPeakLo.y, land::kPeakHi.y}) fixed("Snow bank", {((z > 0 ? 484 : 452) + land::kPeakHi.x) * 0.5f, 1.2f, z}, {land::kPeakHi.x - (z > 0 ? 484 : 452), 2.6f, 1.6f}, M::Stone, kSnow, kWhite);
    fixed("Snow bank", {land::kPeakHi.x, 1.2f, 36}, {1.6f, 2.6f, 228}, M::Stone, kSnow, kWhite);

    const glm::vec3 pine(0.86f, 0.60f, 0.36f), dark(0.55f, 0.36f, 0.24f), red(0.62f, 0.26f, 0.17f), pale(1.0f, 0.82f, 0.58f);
    buildChalet(d, "Ski hotel", {551, 0, 53}, 1, pine, 8, 3);
    buildChalet(d, "Mountain inn", {541, 0, 14}, -1, dark, 4, 2);
    buildChalet(d, "Chalet Edelweiss", {559, 0, 15}, -1, red, 3, 2);
    buildChalet(d, "Chalet Marmot", {573, 0, 12}, -1, pale, 3, 2);
    buildChalet(d, "Ski shop", {503, 0, 17}, -1, red, 4, 1);
    buildChalet(d, "Bakery on the hill", {502, 0, 50}, 1, pale, 3, 2);
    buildChalet(d, "Chalet Larch", {504, 0, -14}, -1, pine, 3, 2);
    buildChalet(d, "Chalet Fox", {539, 0, -18}, -1, dark, 3, 2);
    buildChalet(d, "Chalet Bear", {556, 0, -22}, -1, pine, 3, 2);
    buildChalet(d, "Chalet Owl", {503, 0, 84}, 1, dark, 3, 2);
    buildChalet(d, "Chalet Hare", {540, 0, 86}, 1, red, 3, 2);
    buildChalet(d, "Chalet Stag", {541, 0, 116}, 1, pale, 3, 2);

    // The ski lift: masts up the mountain, a rope over them, and cabins that go round (stepWilds, drawLift).
    lift_ = {};
    d.site("Ski lift", {kBottom, 0, kLiftZ});
    for (int i = 0; i < kMasts; ++i) {
        const float x = glm::mix(kBottom, kTop, f(i) / (kMasts - 1)), y = up(x, kLiftZ), tall = i == 0 || i == kMasts - 1 ? 5.0f : 9.5f;
        lift_.arms.push_back(buildLiftMast(d, {x, y, kLiftZ}, tall));
        lift_.at.push_back({x, y + 0.6f + tall + 0.15f, kLiftZ});
    }
    for (float x : {kBottom, kTop}) {                        // places to get in and out
        const float y = up(x, kLiftZ + 6);
        fixed("Lift platform", {x + (x > 600 ? 4.0f : -4.0f), y - 1.2f, kLiftZ + (x > 600 ? 2.0f : 0.0f)}, {9, 3, 11}, M::Concrete, -1, glm::vec3(0.7f));
    }
    lift_.down = {kBottom - 4, up(kBottom, kLiftZ + 6) + 0.35f, kLiftZ + 3.5f};
    lift_.up = {kTop + 5, up(kTop, kLiftZ + 6) + 0.35f, kLiftZ + 5};
    lift_.button = control({kBottom - 6, up(kBottom, kLiftZ + 6) + 0.3f, kLiftZ + 5});
    lift_.back = control({kTop + 6, up(kTop, kLiftZ + 6) + 0.3f, kLiftZ + 7});
    // A gun that shoots at the snow, so that it comes down when somebody wants it to.
    gun_ = control({531, 0, 39.5f});
    fixed("Snow gun", {533, 0.7f, 41}, {1.6f, 1.4f, 1.6f}, M::Steel, kPaint, {0.42f, 0.09f, 0.05f});
    fixed("Snow gun", {534.6f, 2.0f, 41}, {4.2f, 0.42f, 0.42f}, M::Steel, kPaint, {0.13f, 0.14f, 0.15f}, glm::angleAxis(0.55f, glm::vec3(0, 0, 1)));

    int n = 0;
    for (int r = 0; r < 9; ++r) {                            // firs on the lower slopes, fewer where the snow comes down
        d.site("Firs", {600 + 9 * f(r), 0, 36}, true);
        for (int i = 0; i < 13; ++i) {
            const float x = 592 + 8.5f * f(r) + 2.5f * f((i * 5 + r) % 4), z = -52 + 14.5f * f(i) + 3.0f * f((i * 7 + r * 3) % 4);
            if (std::abs(z - kLiftZ) < 7 || (std::abs(z - land::kGully) < 34 && (i + r) % 3)) continue;
            addPine(d, {x, up(x, z) - 0.15f, z}, 1.35f + 0.25f * f(n++ % 4));
        }
    }
    d.site("Village trees", {520, 0, 40}, true);
    for (glm::vec2 p : {glm::vec2(490, -40), {493, -52}, {508, -44}, {532, -46}, {548, -50}, {564, -48}, {576, -36}, {490, 104}, {496, 118}, {508, 112}, {530, 136}, {552, 138}, {490, 66}, {530, 66}, {577, 70}, {528, -34}, {574, 84}}) addPine(d, {p.x, 0, p.y}, 1.2f + 0.2f * f(n++ % 5));
    d.site("Snowmen", {530, 0, 45}, true);
    for (glm::vec2 p : {glm::vec2(530, 44), {512, 60}, {549, 40}, {552, 24}, {529, 100}}) addSnowman(d, {p.x, 0, p.y});
    d.site("Street lights", {520, 0, 32}, true);
    for (float x : {496.0f, 534.0f, 562.0f}) addStreetLight(d, {x, 0, 38}, {0, 0, -1});
    for (float z : {-30.0f, 0.0f, 62.0f, 92.0f}) addStreetLight(d, {526, 0, z}, {-1, 0, 0});
    d.site("Cars", {512, 0, 40}, true);
    addCar(d, {512, 0.002f, 72}, false, {0.10f, 0.32f, 0.50f});
    addCar(d, {529, 0.002f, 4}, false, {0.75f, 0.45f, 0.04f});
    addCar(d, {545, 0.002f, 41}, true, {0.60f, 0.10f, 0.06f});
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
    fixed("Canyon wall", {-204, 1.5f, 150.6f}, {240, 9.0f, 1.2f}, M::Stone, kStrata, kWhite);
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
    buildAdobe(d, "Desert school", {-128, 0, 74}, 5, 3, 1, 1, ochre);
    buildAdobe(d, "Ranch", {-238, 0, 62}, 4, 3, 1, 1, clay);
    buildAdobe(d, "Ranch barn", {-256, 0, 64}, 3, 3, 1, 1, rose);
    buildPetrolStation(d, {-124, 0, 50}, 1);
    buildWaterTower(d, {-106, 0, 14});
    buildShops(d, "Desert motel", {-108, 0, -14}, 4, {1.15f, 0.72f, 0.50f}, -1);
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
    for (int k : {land::Steppe, land::Coast, land::Foot}) hills(k, kWild, k == land::Steppe ? kStrata : static_cast<int>(Surface::Stone), glm::vec3(0));
    fixed("Hedge", {68, 1.4f, land::kSteppeLo.y}, {56, 2.8f, 1.6f}, M::Stone, static_cast<int>(Surface::Fabric), {0.09f, 0.19f, 0.05f});
    fixed("Snow bank", {414, 0.8f, land::kFootHi.y}, {142, 3.4f, 1.6f}, M::Stone, kWild, glm::vec3(0));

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
        ObjectDesc o;
        o.name = "Boulder";
        o.shape = ShapeKind::Rock;
        o.size = glm::vec3(size);
        o.mat = M::Stone;
        o.tint = tint;
        o.at = {{p.x, up(p.x, p.y) + size * 0.42f, p.y}, glm::angleAxis(random(0, 6), glm::vec3(0, 1, 0))};
        o.dynamic = up(p.x, p.y) == 0;                       // on a slope they would roll away
        physics_.add(o);
    };
    struct Patch { glm::vec2 lo, hi; int tries; const char* name; };
    const Patch patches[] = {{{-140, -92}, {94, 20}, 150, "Dry country"}, {{-82, -272}, {94, -90}, 230, "Dry hills"}, {{-136, 44}, {94, 142}, 150, "Dunes"},
                             {{348, 97}, {482, 146}, 90, "Rise"}, {{454, -74}, {500, 92}, 90, "Snow line"}, {{98, -88}, {450, -76}, 60, "Edge of the city"}, {{400, -150}, {630, -84}, 50, "Edge of the base"}};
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
        if (c.snow > 0.12f || p.x > 342) {
            if (r < 0.35f + 0.4f * c.snow) addPine(d, at, size * 1.35f);
            else if (r < 0.80f) addBush(d, at, size, glm::mix(glm::vec3(0.12f, 0.19f, 0.06f), glm::vec3(0.16f, 0.14f, 0.08f), c.snow));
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

// ---------------------------------------------------------------- the lift

bool District::liftRuns() const { return !lift_.arms.empty() && std::all_of(lift_.arms.begin(), lift_.arms.end(), [&](ObjectId i) { return destruction_.isStanding(i); }); }

// Where a cabin is, `t` rounds from the start: up on one side of the masts, down on the other.
glm::vec3 District::cabin(float t) const {
    t -= std::floor(t);
    const bool back = t >= 0.5f;
    const float along = (back ? 2 - 2 * t : 2 * t) * static_cast<float>(lift_.at.size() - 1);
    const size_t i = std::min(static_cast<size_t>(along), lift_.at.size() - 2);
    const float k = along - static_cast<float>(i);
    return glm::mix(lift_.at[i], lift_.at[i + 1], k) + glm::vec3(0, -4.0f * 0.9f * k * (1 - k), back ? -2.3f : 2.3f);
}

namespace {
constexpr int kCabins = 12;
const glm::vec3 kCabinSize(1.7f, 1.9f, 1.5f);
glm::vec3 cabinPaint(int i) { return i % 3 == 0 ? glm::vec3(0.70f, 0.08f, 0.04f) : i % 3 == 1 ? glm::vec3(0.75f, 0.50f, 0.05f) : glm::vec3(0.08f, 0.30f, 0.50f); }
}

void District::stepLift() {
    if (lift_.arms.empty()) return;
    if (liftRuns()) { lift_.turn = std::fmod(lift_.turn + Physics::kStep / 95, 1.0f); lift_.whole = true; return; }
    if (!lift_.whole) return;
    lift_.whole = false;                                     // the rope is off: the cabins fall
    for (int i = 0; i < kCabins; ++i) {
        ObjectDesc o;
        o.name = "Lift cabin";
        o.size = kCabinSize;
        o.mat = M::Steel;
        o.fill = 0.05f;
        o.surface = kPaint;
        o.tint = cabinPaint(i);
        o.at.pos = cabin(lift_.turn + f(i) / kCabins) - glm::vec3(0, 1.9f, 0);
        physics_.add(o);
    }
}

void District::drawLift(std::vector<DrawItem>& out) const {
    if (lift_.at.empty()) return;
    auto bar = [&](glm::vec3 a, glm::vec3 b, float thick) {
        DrawItem d;
        d.pos = (a + b) * 0.5f;
        d.size = {thick, thick, glm::distance(a, b)};
        const glm::vec3 w = glm::normalize(b - a);
        d.rot = glm::rotation(glm::vec3(0, 0, 1), w);
        d.surface = kPaint;
        d.tint = glm::vec3(0.05f);
        out.push_back(d);
    };
    for (size_t i = 0; i + 1 < lift_.at.size(); ++i) {
        if (!destruction_.isStanding(lift_.arms[i]) || !destruction_.isStanding(lift_.arms[i + 1])) continue;
        const float n = f(static_cast<int>(lift_.at.size()) - 1);
        for (int k = 0; k < 4; ++k) for (int side = 0; side < 2; ++side) {
            const float a = (f(static_cast<int>(i)) + f(k) * 0.25f) / n * 0.5f, b = (f(static_cast<int>(i)) + f(k + 1) * 0.25f - 0.0001f) / n * 0.5f;
            bar(cabin(side ? 0.99999f - a : a), cabin(side ? 0.99999f - b : b), 0.07f);
        }
    }
    if (!liftRuns()) return;
    for (int i = 0; i < kCabins; ++i) {
        const glm::vec3 p = cabin(lift_.turn + f(i) / kCabins);
        DrawItem d;
        d.pos = p - glm::vec3(0, 1.9f, 0);
        d.size = kCabinSize;
        d.bevel = 0.12f;
        d.surface = kPaint;
        d.tint = cabinPaint(i);
        out.push_back(d);
        d.pos.y += 0.25f;
        d.size += glm::vec3(0.04f, -1.1f, 0.04f);
        d.bevel = 0;
        d.tint = {0.03f, 0.05f, 0.07f};
        d.roughness = 0.3f;
        out.push_back(d);
        bar(p, p - glm::vec3(0, 1.0f, 0.001f), 0.09f);
    }
}
} // namespace fr
