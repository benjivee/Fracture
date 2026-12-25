#include "game/district.h"
#include "game/city_buildings.h"
#include "game/structures.h"
#include "physics/land.h"
#include "game/yard.h"
#include "tools/spawner.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
enum Item { Block, Crate, Beam, Plank, Slab, Brick, Column, Barrel, Ball, Rock };
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kPainted = static_cast<int>(Surface::PaintedMetal), kHazard = static_cast<int>(Surface::Hazard),
              kSmooth = static_cast<int>(Surface::PaintedSmooth);
constexpr glm::vec3 kYellow(0.80f, 0.52f, 0.05f), kRed(0.62f, 0.05f, 0.03f);
constexpr glm::vec3 kCrane(64, 0, 56);
constexpr float kCraneTop = 9.0f;
} // namespace

ObjectId District::fixed(const char* name, glm::vec3 at, glm::vec3 size, M m, int surface, glm::vec3 tint, glm::quat rot) {
    ObjectDesc d;
    d.name = name;
    d.size = size;
    d.mat = m;
    d.surface = surface;
    d.tint = tint;
    d.dynamic = false;
    d.at = {at, rot};
    return physics_.add(d);
}
ObjectId District::loose(int item, M m, glm::vec3 at, float yaw, float scale) {
    ObjectDesc d = describe(item, m, scale);
    d.at = {at, glm::angleAxis(yaw, glm::vec3(0, 1, 0))};
    return physics_.add(d);
}
ObjectId District::drum(glm::vec3 at, bool fuel, glm::vec3 tint) {
    ObjectDesc d = describe(Barrel, M::Steel, 1);
    d.name = fuel ? "Fuel drum" : "Empty drum";
    d.surface = kSmooth;
    d.tint = tint;
    if (fuel) { d.blast = 1.5f; d.fill = 0.09f; }
    d.at.pos = at;
    return physics_.add(d);
}

void District::build() {
    paint_.clear();
    places_.clear();
    roads_.clear();
    door_ = {};
    crane_ = {};
    radar_ = {};
    belt_ = {};
    pools_.clear();
    mill_ = {};
    bell_ = ring_ = kNoObject;
    rang_.reset();
    news_.clear();
    destruction_.clear();
    const YardInfo yard = buildYard(physics_, true);
    ground();
    streets();
    surroundings();
    destruction_.site("Office", yard.building);
    office = buildTwoStorey(destruction_, yard.building);
    buildFactory(destruction_, {57, 0, 4});
    const WarehouseDoor w = buildWarehouse(destruction_, {-22, 0, 57});
    buildBrickHouse(destruction_, "Workshop", {3, 0, 50}, 8, 5);
    buildChimney(destruction_, {15, 0, 58});
    buildWaterTower(destruction_, {55, 0, -20});
    buildBrickHouse(destruction_, "Old gatehouse", kCrane, 4, 2);
    city();
    harbour();
    valley();
    base();
    frost();
    desert();
    country();
    destruction_.settle();

    // The warehouse door runs along the outside of the wall.
    door_.shut = {-22 + 2, 0.15f + 2.33f, 57 - 6 - 0.20f};
    door_.panel = fixed("Warehouse door", door_.shut, {3.95f, 4.6f, 0.10f}, M::Steel, kPainted, {0.70f, 0.40f, 0.06f});
    door_.lintel = w.lintel;
    door_.slide = w.slide;
    door_.button = control({-22 + 4.9f, 0, 57 - 7.2f});
    machines();
    goods();
    physics_.settle();
    physics_.system().OptimizeBroadPhase();
    auto on = [](const char* name, glm::vec2 p, float yaw, float pitch) { return Place{name, {p.x, land::height(p) + 0.2f, p.y}, yaw, pitch}; };
    places_.insert(places_.end(), {{"Snow village", {520, 0.2f, 44}, -1.75f, 0.10f}, {"Ski hotel", {531, 0.2f, 40}, -2.35f, 0.10f}, {"Ski lift", {lift_.down.x - 3, 0.6f, lift_.down.z + 4}, -1.2f, 0.12f}, {"Top of Frost Peak", lift_.up, 1.35f, -0.16f},
               on("Dust Hills", {-20, -122}, 0.5f, 0.02f), on("Sunset Beach", {2, 143}, 2.7f, -0.02f), on("Snowline", {440, 112}, -0.95f, 0.10f),
               {"Canyon town", {-150, 0.2f, 24}, 0.85f, 0.04f}, {"Canyon dam", {-189, 0.2f, -116}, 0.25f, 0.14f}, {"On the dam", {land::kRiver + 3, 19.7f, land::kDam}, 3.14f, -0.10f}, {"Canyon hotel", {-150, 0.2f, 40}, 2.2f, 0.05f}, {"Rock arch", {-246, 0.2f, 40}, 1.3f, 0.10f}, {"Solar field", {-228, 0.2f, -2}, 0.95f, 0.02f}});
    places_.insert(places_.end(), {{"Harbor Bay", {166, 0.2f, 97}, 3.05f, 0.06f}, {"Container yard", {180, 0.2f, 108}, -2.3f, 0.10f}, {"Freighter", {199, 0.2f, 162.5f}, -2.25f, 0.14f}, {"Fishing pier", {150, 0.2f, 160}, 3.14f, -0.05f}, {"Lighthouse", {337, 0.6f, 236}, 3.14f, 0.25f}, {"Fuel depot", {298, 0.2f, 134}, -2.2f, 0.06f},
               {"Green Valley", {166, 0.2f, -84}, 0.15f, 0.04f}, {"Farm", {129, 0.2f, -90}, 0.35f, 0.06f}, {"Windmill", {158, 0.2f, -116}, 0.55f, 0.25f}, {"Greenhouses", {176, 0.2f, -92}, -0.75f, 0.02f}, {"Village", {278, 0.2f, -226}, -0.75f, 0.12f}, {"Forest cabin", {128, 0.2f, -250}, 0, 0.02f},
               {"Street corner", {29, 0.2f, 38.6f}, -0.70f}, {"Test yard", {-2.5f, 0.1f, 8.5f}, 2.06f}, {"Warehouse", {-17, 0.1f, 41}, 2.75f}, {"Workshop", {5, 0.1f, 39.5f}, 3.0f},
               {"Chimney", {22, 0.1f, 46}, 2.6f}, {"Factory", {45, 0.1f, 19}, -0.68f}, {"Water tower", {46, 0.1f, -10}, -0.75f}, {"Wrecking crane", {55, 0.1f, 46.5f}, -2.35f}});
}

void District::ground() {
    auto tile = [&](float x0, float x1, float z0, float z1, float top, M m, int surface, glm::vec3 tint) {
        return fixed("Ground", {(x0 + x1) * 0.5f, top - 0.5f, (z0 + z1) * 0.5f}, {x1 - x0, 1, z1 - z0}, m, surface, tint);
    };
    const glm::vec3 road(0.62f), lot(0.92f), slab(0.78f, 0.77f, 0.74f), walk(1.05f);
    const float x0 = kDistrictLo.x, x1 = kDistrictHi.x, z0 = kDistrictLo.y, z1 = kDistrictHi.y;
    tile(x0, x1, 28, 36, 0, M::Concrete, kAsphalt, road);
    tile(32, 40, z0, 28, 0, M::Concrete, kAsphalt, road);
    tile(32, 40, 36, z1, 0, M::Concrete, kAsphalt, road);
    roads_ = {{{x0, 28}, {x1, 36}}, {{32, z0}, {40, z1}}};
    tile(x0, 30, z0, 26, 0, M::Concrete, kAsphalt, lot);
    tile(42, x1, z0, 26, 0, M::Concrete, -1, slab);
    tile(x0, 30, 38, z1, 0, M::Concrete, -1, slab);
    tile(42, x1, 38, z1, 0, M::Concrete, kAsphalt, lot);
    // Pavements, a kerb higher than the road.
    for (auto [a, b] : {std::pair{x0, 32.0f}, {40.0f, x1}}) { tile(a, b, 26, 28, 0.12f, M::Concrete, -1, walk); tile(a, b, 36, 38, 0.12f, M::Concrete, -1, walk); }
    for (auto [a, b] : {std::pair{z0, 26.0f}, {38.0f, z1}}) { tile(30, 32, a, b, 0.12f, M::Concrete, -1, walk); tile(40, 42, a, b, 0.12f, M::Concrete, -1, walk); }
}

void District::line(glm::vec3 at, glm::vec3 size, glm::vec3 tint) {
    DrawItem d;
    d.pos = at;
    d.size = size;
    d.surface = kSmooth;
    d.tint = tint;
    paint_.push_back(d);
}

void District::streets() {
    for (float x = kDistrictLo.x + 3; x < kDistrictHi.x; x += 6) if (x < 28 || x > 44) line({x, 0.012f, 32}, {2.6f, 0.03f, 0.14f});
    for (float z = kDistrictLo.y + 3; z < kDistrictHi.y; z += 6) if (z < 24 || z > 40) line({36, 0.012f, z}, {0.14f, 0.03f, 2.6f});
    for (int i = 0; i < 7; ++i) {                            // crossings
        const float t = -3.0f + static_cast<float>(i);
        line({29.6f, 0.012f, 32 + t}, {2.4f, 0.03f, 0.5f});
        line({42.4f, 0.012f, 32 + t}, {2.4f, 0.03f, 0.5f});
        line({36 + t, 0.012f, 25.6f}, {0.5f, 0.03f, 2.4f});
        line({36 + t, 0.012f, 38.4f}, {0.5f, 0.03f, 2.4f});
    }
    for (int i = 0; i < 7; ++i) line({44 + 2.6f * static_cast<float>(i), 0.012f, 22}, {0.10f, 0.03f, 4.6f});       // parking bays by the factory
    // Street lights.
    destruction_.site("Street lights", {36, 0, 32}, true);
    auto lamp = [&](float x, float z, glm::vec3 arm) { addStreetLight(destruction_, {x, 0, z}, arm); };
    for (float x = -34; x < kDistrictHi.x; x += 21) if (x < 28 || x > 44) { lamp(x, 27, {0, 0, 1}); lamp(x + 10, 37, {0, 0, -1}); }
    for (float z : {-28.0f, -8.0f, 12.0f, 50.0f, 68.0f}) { lamp(31, z, {1, 0, 0}); lamp(41, z + 8, {-1, 0, 0}); }
}

void District::hall(glm::vec3 at, glm::vec3 size, glm::vec3 tint) {
    fixed("Works", at + glm::vec3(0, size.y * 0.5f, 0), size, M::Steel, kPainted, tint);
    fixed("Works", at + glm::vec3(0, size.y + 0.4f, 0), {size.x + 0.8f, 0.8f, size.z + 0.8f}, M::Concrete, -1, glm::vec3(0.6f));
    const int bands = std::max(2, static_cast<int>(size.y / 6));
    for (int i = 0; i < bands; ++i) {                        // dark bands of windows on every side
        DrawItem d;
        d.pos = at + glm::vec3(0, size.y * (static_cast<float>(i) + 0.75f) / (static_cast<float>(bands) + 0.35f), 0);
        d.size = {size.x + 0.12f, 1.3f, size.z + 0.12f};
        d.surface = kSmooth;
        d.tint = {0.05f, 0.07f, 0.09f};
        d.roughness = 0.35f;
        paint_.push_back(d);
    }
}

void District::surroundings() {
    // The wall around the district.
    const float x0 = kDistrictLo.x, x1 = kDistrictHi.x, z0 = kDistrictLo.y, z1 = kDistrictHi.y;
    for (float z : {z0, z1}) for (float x = x0 + 5; x < x1; x += 10) {
        fixed("District wall", {x, 1.6f, z}, {9.7f, 3.2f, 0.25f}, M::Concrete, -1, glm::vec3(0.9f));
        fixed("District wall", {x + 5, 1.75f, z}, {0.45f, 3.5f, 0.45f}, M::Concrete, -1, glm::vec3(0.78f));
    }
    for (float x : {x0, x1}) for (float z = z0 + 4.75f; z < z1; z += 9.5f) {
        if (z > 22 && z < 42) continue;                      // the gates to the city and to Red Canyon
        fixed("District wall", {x, 1.6f, z}, {0.25f, 3.2f, 9.2f}, M::Concrete, -1, glm::vec3(0.9f));
        fixed("District wall", {x, 1.75f, z + 4.75f}, {0.45f, 3.5f, 0.45f}, M::Concrete, -1, glm::vec3(0.78f));
    }
    for (float x : {x0, x1}) for (float z : {23.6f, 40.4f}) fixed("District wall", {x, 1.6f, z}, {0.25f, 3.2f, 4.4f}, M::Concrete, -1, glm::vec3(0.9f));
    for (float x : {x0, x1}) for (float z : {25.7f, 38.3f}) fixed("Gate post", {x, 2.3f, z}, {0.7f, 4.6f, 0.7f}, M::Concrete, kHazard);
    // Works beyond the wall. They close the view and cannot be reached or broken.
    hall({-20, 0, -58}, {44, 13, 22}, {0.52f, 0.56f, 0.58f});
    hall({32, 0, -64}, {30, 19, 20}, {0.60f, 0.42f, 0.32f});
    hall({72, 0, -60}, {34, 11, 24}, {0.40f, 0.50f, 0.54f});
    hall({-12, 0, 100}, {50, 12, 22}, {0.50f, 0.46f, 0.42f});
    hall({54, 0, 104}, {44, 16, 24}, {0.44f, 0.52f, 0.56f});
    auto stack = [&](float x, float z, float height, float wide) {
        ObjectDesc d;
        d.name = "Works";
        d.shape = ShapeKind::Cylinder;
        d.size = {wide, height, wide};
        d.mat = M::Concrete;
        d.dynamic = false;
        for (int i = 0; i < 4; ++i) {
            d.size.y = i ? 2.0f : height;
            d.at.pos = {x, i ? height - 1.0f - 4.0f * static_cast<float>(i - 1) : height * 0.5f, z};
            if (i) { d.size.x = d.size.z = wide + 0.06f; d.tint = {0.75f, 0.12f, 0.06f}; d.surface = kSmooth; }
            physics_.add(d);
        }
    };
    stack(8, -62, 46, 4.0f);
    stack(16, -60, 38, 3.4f);
}

ObjectId District::control(glm::vec3 at) {
    fixed("Control post", at + glm::vec3(0, 0.55f, 0), {0.12f, 1.1f, 0.12f}, M::Steel, kSmooth, {0.10f, 0.11f, 0.12f});
    fixed("Control post", at + glm::vec3(0, 1.22f, 0), {0.36f, 0.36f, 0.20f}, M::Steel, kHazard);
    return fixed("Button", at + glm::vec3(0, 1.22f, -0.12f), {0.19f, 0.19f, 0.10f}, M::Plastic, kSmooth, {0.05f, 0.55f, 0.10f});
}

void District::machines() {
    // Wrecking crane: a trolley drags a steel ball along a beam, through whatever stands below.
    const float reach = 12;
    for (float x : {-reach - 1, reach + 1}) for (float z : {-3.5f, 3.5f}) fixed("Crane", kCrane + glm::vec3(x, kCraneTop * 0.5f, z), {0.45f, kCraneTop, 0.45f}, M::Steel, kSmooth, kYellow);
    for (float x : {-reach - 1, reach + 1}) fixed("Crane", kCrane + glm::vec3(x, kCraneTop + 0.25f, 0), {0.45f, 0.5f, 7.5f}, M::Steel, kSmooth, kYellow);
    fixed("Crane", kCrane + glm::vec3(0, kCraneTop + 0.75f, 0), {2 * reach + 2.6f, 0.5f, 0.6f}, M::Steel, kHazard);
    crane_.lo = kCrane.x - reach + 1;
    crane_.hi = kCrane.x + reach - 1;
    crane_.x = crane_.lo;
    crane_.trolley = fixed("Crane trolley", {crane_.x, kCraneTop + 0.32f, kCrane.z}, {1.1f, 0.35f, 1.0f}, M::Steel, kSmooth, {0.15f, 0.16f, 0.18f});
    ObjectDesc b;
    b.name = "Wrecking ball";
    b.shape = ShapeKind::Sphere;
    b.size = glm::vec3(1.3f);
    b.mat = M::Steel;
    b.fill = 0.6f;                                           // about 5 tonnes
    b.tint = glm::vec3(0.30f);
    b.at.pos = {crane_.x, 1.85f, kCrane.z};
    crane_.ball = physics_.add(b);
    physics_.tie(crane_.ball, {crane_.x, kCraneTop + 0.15f, kCrane.z}, kCraneTop + 0.15f - 2.5f);
    crane_.button = control({57, 0, 47.4f});

    // Conveyor beside the factory. It drops what it carries into a skip.
    const glm::vec3 at(76, 0, 4);
    for (int i = 0; i < 4; ++i) {
        const float z = at.z + 6 - 3 * static_cast<float>(i);
        belt_.belts.push_back(fixed("Conveyor", {at.x, 1.0f, z}, {1.2f, 0.14f, 3.0f}, M::Rubber));
        for (float s : {-1.0f, 1.0f}) {
            fixed("Conveyor", {at.x + s * 0.68f, 1.04f, z}, {0.10f, 0.34f, 3.0f}, M::Steel, kSmooth, kYellow);
            fixed("Conveyor", {at.x + s * 0.60f, 0.46f, z}, {0.10f, 0.92f, 0.10f}, M::Steel, kSmooth, {0.2f, 0.22f, 0.24f});
        }
    }
    belt_.button = control({at.x - 1.7f, 0, at.z + 4});
    const glm::vec3 skip = at + glm::vec3(0, 0, -7.1f), green(0.10f, 0.26f, 0.16f);
    fixed("Skip", skip + glm::vec3(0, 0.08f, 0), {3.2f, 0.12f, 3.0f}, M::Steel, kPainted, green);
    fixed("Skip", skip + glm::vec3(0, 0.45f, 1.5f), {3.2f, 0.8f, 0.10f}, M::Steel, kPainted, green);
    fixed("Skip", skip + glm::vec3(0, 0.75f, -1.5f), {3.2f, 1.4f, 0.10f}, M::Steel, kPainted, green);
    for (float s : {-1.0f, 1.0f}) fixed("Skip", skip + glm::vec3(s * 1.6f, 0.60f, 0), {0.10f, 1.1f, 3.1f}, M::Steel, kPainted, green);
    const M load[] = {M::Wood, M::Glass, M::Wood, M::Brick, M::Plastic, M::Wood};
    for (int i = 0; i < 6; ++i) loose(i % 3 == 1 ? Block : Crate, load[i], {at.x, 1.075f + (i % 3 == 1 ? 0.30f : 0.405f), at.z + 6.6f - 1.6f * static_cast<float>(i)}, 0.1f * static_cast<float>(i % 3));
}

void District::pallet(glm::vec3 at, int kind) {
    ObjectDesc d;
    d.name = "Pallet";
    d.size = {1.2f, 0.14f, 1.2f};
    d.mat = M::Wood;
    d.fill = 0.45f;
    d.at.pos = at + glm::vec3(0, 0.072f, 0);
    physics_.add(d);
    const float y = at.y + 0.145f;
    if (kind == 0) for (int r = 0; r < 2; ++r) loose(Crate, M::Wood, {at.x, y + 0.402f + 0.804f * static_cast<float>(r), at.z}, 0.12f * static_cast<float>(r));
    if (kind == 1) for (int i = 0; i < 4; ++i) drum({at.x + (i % 2 ? 0.31f : -0.31f), y + 0.452f, at.z + (i / 2 ? 0.31f : -0.31f)}, true, kRed);
    if (kind == 2) for (int r = 0; r < 4; ++r) for (int i = 0; i < 2; ++i) {
        d.name = "Bricks";
        d.size = {0.55f, 0.24f, 1.1f};
        d.mat = M::Brick;
        d.fill = 0.95f;
        d.at.pos = {at.x + (i ? 0.28f : -0.28f), y + 0.122f + 0.243f * static_cast<float>(r), at.z};
        physics_.add(d);
    }
    if (kind == 3) for (int r = 0; r < 5; ++r) {
        d.name = "Sheet glass";
        d.size = {1.1f, 0.03f, 1.1f};
        d.mat = M::Glass;
        d.fill = 1;
        d.at.pos = {at.x, y + 0.017f + 0.032f * static_cast<float>(r), at.z};
        physics_.add(d);
    }
}

void District::goods() {
    // Inside and in front of the warehouse. Its floor is 15 cm above the ground.
    for (int i = 0; i < 5; ++i) pallet({-32.0f + 2.1f * static_cast<float>(i), 0.15f, 60.6f}, i == 1 ? 2 : i == 3 ? 3 : 0);
    for (int i = 0; i < 4; ++i) pallet({-31.5f + 2.2f * static_cast<float>(i), 0.15f, 54.0f}, i % 2 ? 2 : 0);
    pallet({-13.0f, 0.15f, 60.2f}, 1);
    pallet({-29.0f, 0, 45.5f}, 0);
    pallet({-26.6f, 0, 45.2f}, 2);
    // Fuel beside the workshop and the factory: hit it hard and stand back.
    pallet({11.0f, 0, 47.2f}, 1);
    pallet({66.0f, 0, 9.5f}, 1);
    pallet({66.2f, 0, 7.6f}, 1);
    for (int i = 0; i < 5; ++i) drum({50.5f + 0.75f * static_cast<float>(i), 0.452f, 13.2f}, i % 2 == 0, i % 2 ? glm::vec3(0.10f, 0.30f, 0.60f) : kRed);
    // Tyres, barriers, plastic drums along the road works, pipes.
    for (int s = 0; s < 3; ++s) for (int r = 0; r < 5; ++r) {
        ObjectDesc d;
        d.name = "Tyre";
        d.shape = ShapeKind::Cylinder;
        d.size = {0.74f, 0.24f, 0.74f};
        d.mat = M::Rubber;
        d.fill = 0.45f;
        d.at.pos = {9.0f + 0.82f * static_cast<float>(s), 0.122f + 0.243f * static_cast<float>(r), 43.6f};
        physics_.add(d);
    }
    for (int i = 0; i < 6; ++i) {
        ObjectDesc d;
        d.name = "Road barrier";
        d.size = {1.9f, 0.82f, 0.40f};
        d.mat = M::Concrete;
        d.at.pos = {47.0f + 2.1f * static_cast<float>(i), 0.412f, 29.2f};
        physics_.add(d);
    }
    for (int i = 0; i < 6; ++i) {
        ObjectDesc d = describe(Barrel, M::Plastic, 0.85f);
        d.name = "Traffic drum";
        d.tint = i % 2 ? glm::vec3(0.95f, 0.30f, 0.03f) : glm::vec3(0.9f);
        d.at.pos = {46.5f + 2.6f * static_cast<float>(i), 0.385f, 30.6f};
        physics_.add(d);
    }
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 4 - r; ++i) {
        ObjectDesc d;
        d.name = "Concrete pipe";
        d.shape = ShapeKind::Cylinder;
        d.size = {0.7f, 3.0f, 0.7f};
        d.mat = M::Concrete;
        d.fill = 0.5f;
        d.at = {{82.0f + 0.705f * (static_cast<float>(i) + 0.5f * static_cast<float>(r)), 0.352f + 0.611f * static_cast<float>(r), 46}, glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0))};
        physics_.add(d);
    }
    for (float x : {81.5f, 84.65f}) fixed("Stop", {x - 0.05f, 0.2f, 46}, {0.12f, 0.4f, 2.4f}, M::Steel, kHazard);
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 4; ++i) loose(Beam, M::Steel, {46.0f + 0.32f * static_cast<float>(i), 0.102f + 0.203f * static_cast<float>(r), -30});
    for (int i = 0; i < 7; ++i) loose(Plank, M::Wood, {-3.4f, 0.026f + 0.0505f * static_cast<float>(i), 42.6f}, 1.45f);
    for (int i = 0; i < 4; ++i) loose(Rock, M::Stone, {72.0f + 2.1f * static_cast<float>(i % 2), 0.45f, -24.0f + 2.4f * static_cast<float>(i / 2)}, static_cast<float>(i), 1.5f);
    // Containers.
    struct Box { glm::vec3 at; float yaw; glm::vec3 tint; };
    const Box boxes[] = {{{84, 1.3f, 60}, 0, {0.10f, 0.28f, 0.45f}}, {{84, 1.3f, 63.2f}, 0, {0.62f, 0.18f, 0.08f}}, {{85, 3.9f, 61.6f}, 0.06f, {0.16f, 0.36f, 0.22f}}, {{84, 1.3f, 70}, 0, {0.70f, 0.50f, 0.10f}},
                         {{20, 1.3f, 70}, 0, {0.45f, 0.10f, 0.08f}}, {{6, 1.3f, 71}, 0.03f, {0.20f, 0.30f, 0.42f}}, {{88, 1.3f, -28}, 0, {0.55f, 0.30f, 0.08f}}, {{88, 1.3f, -24.6f}, 0, {0.14f, 0.30f, 0.32f}}};
    for (const Box& b : boxes) {
        ObjectDesc d;
        d.name = "Container";
        d.size = {12.2f, 2.598f, 2.44f};
        d.mat = M::Steel;
        d.fill = 0.006f;                                     // empty, 3.6 tonnes
        d.surface = kPainted;
        d.tint = b.tint;
        d.at = {b.at, glm::angleAxis(b.yaw, glm::vec3(0, 1, 0))};
        physics_.add(d);
    }
}

// All stops of the lift that this door belongs to, from the ground up. A stop that fell is not one any more.
std::vector<ObjectId> District::stops(ObjectId id) const {
    std::vector<ObjectId> out;
    const Object* o = physics_.get(id);
    if (!o || !std::string_view(o->desc.name).starts_with("Lift") || !destruction_.isStanding(id)) return out;
    const auto& all = physics_.objects();
    for (ObjectId i = 0; i < all.size(); ++i)
        if (all[i].alive && std::abs(all[i].curr.pos.x - o->curr.pos.x) < 1 && std::abs(all[i].curr.pos.z - o->curr.pos.z) < 1 && std::string_view(all[i].desc.name) == "Lift" && destruction_.isStanding(i)) out.push_back(i);
    std::sort(out.begin(), out.end(), [&](ObjectId a, ObjectId b) { return all[a].curr.pos.y < all[b].curr.pos.y; });
    return out;
}
int District::nextStop(ObjectId id, const std::vector<ObjectId>& s) const {
    const float y = physics_.objects()[id].curr.pos.y;
    size_t here = 0;
    while (here + 1 < s.size() && physics_.objects()[s[here + 1]].curr.pos.y < y + 0.5f) ++here;
    const int n = static_cast<int>(s.size()), at = static_cast<int>(here);
    const std::string_view name = physics_.objects()[id].desc.name;
    if (name == "Lift up") return at + 1 < n ? at + 1 : at;
    if (name == "Lift down") return std::max(at - 1, 0);
    // The door itself is the fast one: a quarter of the way at a time, and from the top down to the ground.
    const int leap = n < 5 ? 1 : std::max(2, (n - 1) / 4);
    return at == n - 1 ? 0 : std::min((at / leap + 1) * leap, n - 1);
}

const char* District::hint(ObjectId id) const {
    if (const std::vector<ObjectId> s = stops(id); !s.empty()) {
        if (s.size() < 2) return "The lift goes nowhere any more";
        const int to = nextStop(id, s);
        const std::string_view name = physics_.objects()[id].desc.name;
        if (name == "Lift up") return physics_.objects()[s.back()].curr.pos.y < physics_.objects()[id].curr.pos.y + 0.5f ? "This is the top" : "E  one floor up";
        if (name == "Lift down") return physics_.objects()[s.front()].curr.pos.y > physics_.objects()[id].curr.pos.y - 0.5f ? "This is the ground floor" : "E  one floor down";
        return to == 0 ? "E  lift down to the ground" : to == static_cast<int>(s.size()) - 1 ? "E  lift up to the top" : "E  lift up";
    }
    if (id == kNoObject) return nullptr;
    if (id == door_.panel || id == door_.button) return physics_.objects()[door_.panel].desc.dynamic ? nullptr : door_.want ? "E  close the door" : "E  open the door";
    if (id == crane_.button) return "E  run the crane";
    if (id == ring_) return destruction_.isStanding(bell_) ? "E  ring the church bell" : nullptr;
    if (id == lift_.button || id == lift_.back) return !liftRuns() ? "The lift is broken" : id == lift_.back ? "E  take the lift down to the village" : "E  take the lift up the mountain";
    if (id == gun_) return "E  shoot at the snow on the mountain";
    if (id == belt_.button) return belt_.on ? "E  stop the belt" : "E  start the belt";
    return nullptr;
}

std::string District::use(ObjectId id) {
    if (!hint(id)) return {};
    if (const std::vector<ObjectId> s = stops(id); !s.empty()) {
        if (s.size() < 2) return "The lift goes nowhere any more";
        const int to = nextStop(id, s);
        ride_ = physics_.objects()[s[static_cast<size_t>(to)]].curr.pos + glm::vec3(0, -1.2f, -1.45f);
        return to == 0 ? "Ground floor" : "Floor " + std::to_string(to + 1) + " of " + std::to_string(s.size());
    }
    if (id == door_.panel || id == door_.button) { door_.want = !door_.want; return door_.want ? "Door opening" : "Door closing"; }
    if (id == crane_.button) { crane_.right = !crane_.right; return "Crane moving. Stand clear of the ball"; }
    if (id == lift_.button || id == lift_.back) {
        if (!liftRuns()) return "The lift is broken";
        ride_ = id == lift_.back ? lift_.down : lift_.up;
        return id == lift_.back ? "Back in the village" : "The top of Frost Peak";
    }
    if (id == gun_) { fired_ = true; return "Fire!"; }
    if (id == ring_) { rang_ = physics_.objects()[bell_].curr.pos; return "The bell rings"; }
    belt_.on = !belt_.on;
    for (ObjectId b : belt_.belts) physics_.setBelt(b, {0, 0, belt_.on ? -1.4f : 0.0f});
    return belt_.on ? "Belt running" : "Belt stopped";
}

void District::step() {
    stepRegions();
    const float dt = Physics::kStep;
    if (const Object* p = physics_.get(door_.panel); p && !p->desc.dynamic) {
        if (!destruction_.isStanding(door_.lintel)) physics_.loosen(door_.panel);         // nothing left to hang from
        else if (const float to = door_.want ? 1.0f : 0.0f; door_.open != to) {
            door_.open += std::clamp(to - door_.open, -dt / 2.4f, dt / 2.4f);
            physics_.move(door_.panel, door_.shut + door_.slide * door_.open);
        }
    }
    // The trolley speeds up and brakes, so the ball swings like it would on a real crane.
    const float goal = crane_.right ? crane_.hi : crane_.lo, left = goal - crane_.x;
    const float want = std::clamp(left * 2.0f, -7.0f, 7.0f);
    crane_.speed += std::clamp(want - crane_.speed, -6 * dt, 6 * dt);
    if (std::abs(left) < 0.01f && std::abs(crane_.speed) < 0.05f) { crane_.speed = 0; return; }
    crane_.x += crane_.speed * dt;
    physics_.move(crane_.trolley, {crane_.x, kCraneTop + 0.32f, kCrane.z});
    physics_.moveAnchor(crane_.ball, {crane_.x, kCraneTop + 0.15f, kCrane.z});
}
} // namespace fr
