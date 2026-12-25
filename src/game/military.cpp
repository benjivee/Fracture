// The Military Base, east of Green Valley and north of the city: a runway, hangars, a control tower, a store for the nuclear
// bombs, and room for the tanks, the helicopters and the crane.
#include "game/city_buildings.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/kit.h"
#include "game/military.h"
#include "game/structures.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt), kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth);
constexpr float kWest = 342, kEast = 640, kNorth = -290, kSouth = -80, kGate = 390;     // the road from the city comes in at kGate
constexpr float kRunway0 = -284, kRunway1 = -240, kApron = -196, kStrip = -271, kStrip2 = -249, kPi = 3.1415927f;
constexpr float kFloor = 0.15f;                              // of the buildings
const glm::vec3 kGrass(0.40f, 0.56f, 0.22f), kOlive(0.20f, 0.23f, 0.13f), kPale(0.62f, 0.64f, 0.60f), kDark(0.07f, 0.08f, 0.09f), kWhite(0.85f, 0.85f, 0.82f), kRed(0.62f, 0.05f, 0.03f), kYellow(0.80f, 0.52f, 0.04f);
float f(int i) { return static_cast<float>(i); }
}

// A wide steel hall, open towards -z (or +z when front is -1), big enough for a plane.
void buildHangar(Destruction& d, const char* name, glm::vec3 at, glm::vec3 paint, float front) {
    d.site(name, at);
    Kit k{d, at, front};
    constexpr float half = 13, tall = 7.6f, col = 0.40f, bay = 5, deep = 0.80f;
    constexpr int bays = 4;
    const glm::vec3 frame(0.30f, 0.31f, 0.32f);
    auto Z = [&](int i) { return (f(i) - bays * 0.5f) * bay; };
    k.ground({2 * half + 1.2f, 0.5f, bays * bay + 1.2f});
    for (int i = 0; i <= bays; ++i) for (float x : {-half, half}) k.bar("Column", {x, kFloor + tall * 0.5f, Z(i)}, {col, tall, col}, frame);
    for (float x : {-half / 3, half / 3}) k.bar("Column", {x, kFloor + (tall - deep) * 0.5f, Z(bays)}, {0.3f, tall - deep, 0.3f}, frame);
    for (int i = 0; i <= bays; ++i) {
        ObjectDesc o = Kit::desc("Rafter", k.place({0, kFloor + tall - deep * 0.5f, Z(i)}), {2 * half - col, deep, 0.34f}, M::Steel);
        o.fill = 0.16f;
        o.profile = true;
        o.surface = kPaint;
        o.tint = frame;
        k.add(o);
    }
    constexpr int across = 6;
    const float w = 2 * half / across;
    for (int i = 0; i < bays; ++i) for (int j = 0; j < across; ++j) k.sheet("Roof sheet", {(f(j) - (across - 1) * 0.5f) * w, kFloor + tall + 0.04f, Z(i) + bay * 0.5f}, {w, 0.08f, bay}, paint * 1.15f);
    for (int i = 0; i < bays; ++i) for (float x : {-half, half}) for (int q = 0; q < 2; ++q)
        k.sheet("Wall sheet", {x, kFloor + (f(q) + 0.5f) * tall * 0.5f, Z(i) + bay * 0.5f}, {0.06f, tall * 0.5f, bay - col}, paint);
    for (int j = 0; j < 3; ++j) for (int q = 0; q < 2; ++q) {
        const float room = 2 * half / 3 - 0.36f, high = (tall - deep) * 0.5f;
        k.sheet("Wall sheet", {(f(j) - 1) * 2 * half / 3, kFloor + (f(q) + 0.5f) * high, Z(bays)}, {room, high, 0.06f}, paint);
    }
}

// A concrete shaft with a glass room on top.
void buildControlTower(Destruction& d, glm::vec3 at, const char* name) {
    d.site(name, at);
    Kit k{d, at};
    constexpr float half = 2.6f, t = 0.34f, storey = 3.4f, slab = 0.24f;
    constexpr int storeys = 5;
    k.ground({2 * half + 1.4f, 0.8f, 2 * half + 1.4f});
    float y = kFloor;
    for (int s = 0; s < storeys; ++s) {
        const float h = storey - slab;
        for (float x : {-1.0f, 1.0f}) {
            k.part("Wall", {x * (half - t * 0.5f), y + h * 0.5f, 0}, {t, h, 2 * half - 2 * t}, M::Concrete);
            k.part("Wall", {x * (half + 0.7f) * 0.5f, y + h * 0.5f, -half + t * 0.5f}, {half - 0.7f, h, t}, M::Concrete);        // a door or a window between these
        }
        k.part("Wall", {0, y + h * 0.5f, half - t * 0.5f}, {2 * half, h, t}, M::Concrete);
        if (s) k.part("Window", {0, y + 0.9f + 0.8f, -half + t * 0.5f}, {1.4f, 1.6f, 0.03f}, M::Glass);
        if (s) k.part("Wall", {0, y + 0.45f, -half + t * 0.5f}, {1.4f, 0.9f, t * 0.6f}, M::Brick);
        k.part("Floor", {0, y + h + slab * 0.5f, 0}, {2 * half, slab, 2 * half}, M::Concrete);
        y += storey;
    }
    // The room at the top sticks out all round.
    constexpr float wide = 3.3f, high = 2.7f;
    k.part("Floor", {0, y + 0.16f, 0}, {2 * wide, 0.32f, 2 * wide}, M::Concrete);
    y += 0.32f;
    for (float a : {-1.0f, 1.0f}) for (float b : {-1.0f, 1.0f}) k.bar("Post", {a * (wide - 0.2f), y + high * 0.5f, b * (wide - 0.2f)}, {0.18f, high, 0.18f}, kDark);
    for (float s : {-1.0f, 1.0f}) {
        const float len = 2 * wide - 0.4f - 0.18f;
        k.painted("Sill", {0, y + 0.40f, s * (wide - 0.2f)}, {len, 0.80f, 0.10f}, M::Steel, kWhite, 0, 0.3f);
        k.painted("Sill", {s * (wide - 0.2f), y + 0.40f, 0}, {0.10f, 0.80f, len}, M::Steel, kWhite, 0, 0.3f);
        for (float q : {-0.25f, 0.25f}) {
            k.part("Window", {q * len, y + 0.80f + (high - 0.80f) * 0.5f, s * (wide - 0.2f)}, {len * 0.5f, high - 0.80f, 0.04f}, M::Glass);
            k.part("Window", {s * (wide - 0.2f), y + 0.80f + (high - 0.80f) * 0.5f, q * len}, {0.04f, high - 0.80f, len * 0.5f}, M::Glass);
        }
    }
    k.painted("Roof", {0, y + high + 0.12f, 0}, {2 * wide, 0.24f, 2 * wide}, M::Steel, kWhite, 0, 0.05f);
    k.painted("Red stripe", {0, y + high + 0.24f + 0.25f, 0}, {2.4f, 0.5f, 2.4f}, M::Steel, kRed, 0, 0.1f);
    k.bar("Aerial", {0, y + high + 0.74f + 1.8f, 0}, {0.14f, 3.6f, 0.14f}, kRed);
}

// Thick concrete, open to the front.
void buildBunker(Destruction& d, const char* name, glm::vec3 at, float front) {
    d.site(name, at);
    Kit k{d, at, front};
    constexpr float half = 6, deep = 9, tall = 3.4f, t = 0.5f;
    k.ground({2 * half + 1, 0.8f, deep + 1});
    auto wall = [&](glm::vec3 p, glm::vec3 s) { ObjectDesc o = Kit::desc("Bunker wall", k.place(p), s, M::Concrete); o.tint = {0.62f, 0.66f, 0.54f}; k.add(o); };
    for (int i = 0; i < 3; ++i) for (float x : {-1.0f, 1.0f}) wall({x * (half - t * 0.5f), kFloor + tall * 0.5f, (f(i) - 1) * deep / 3}, {t, tall, deep / 3});
    for (int i = 0; i < 3; ++i) wall({(f(i) - 1) * (2 * half - 2 * t) / 3, kFloor + tall * 0.5f, deep * 0.5f - t * 0.5f}, {(2 * half - 2 * t) / 3, tall, t});
    for (float x : {-1.0f, 1.0f}) wall({x * 3.7f, kFloor + tall * 0.5f, -deep * 0.5f + t * 0.5f}, {2 * (half - t) - 7.4f, tall, t});
    for (float x : {-1.9f, 1.9f}) wall({x, kFloor + tall * 0.5f, 0.2f}, {0.4f, tall, 0.4f});                              // pillars
    wall({0, kFloor + tall + 0.25f, -deep / 3}, {2 * half, 0.5f, deep / 3});
    wall({0, kFloor + tall + 0.25f, 0}, {2 * half, 0.5f, deep / 3});
    wall({0, kFloor + tall + 0.25f, deep / 3}, {2 * half, 0.5f, deep / 3});
    k.painted("Warning stripe", {0, kFloor + tall + 0.25f, -deep * 0.5f - 0.03f}, {4.6f, 0.36f, 0.06f}, M::Steel, kYellow, 0, 0.3f);
}

// Four legs and a cabin, to look over the wall.
void buildGuardTower(Destruction& d, const char* name, glm::vec3 at) {
    d.site(name, at);
    Kit k{d, at};
    constexpr float leg = 1.4f, tall = 6;
    k.ground({3.8f, 0.6f, 3.8f});
    for (float x : {-leg, leg}) for (float z : {-leg, leg}) k.bar("Leg", {x, kFloor + tall * 0.5f, z}, {0.22f, tall, 0.22f}, kOlive);
    for (float s : {-leg, leg}) { k.bar("Brace", {0, kFloor + 3, s}, {2 * leg - 0.22f, 0.18f, 0.12f}, kOlive); k.bar("Brace", {s, kFloor + 3, 0}, {0.12f, 0.18f, 2 * leg - 0.22f}, kOlive); }
    float y = kFloor + tall;
    k.painted("Platform", {0, y + 0.08f, 0}, {3.8f, 0.16f, 3.8f}, M::Steel, kDark, 0, 0.35f);
    y += 0.16f;
    for (float x : {-1.8f, 1.8f}) for (float z : {-1.8f, 1.8f}) k.painted("Post", {x, y + 1.2f, z}, {0.14f, 2.4f, 0.14f}, M::Wood, kOlive * 1.6f);
    for (float s : {-1.8f, 1.8f}) {
        k.painted("Cabin wall", {0, y + 0.5f, s}, {3.46f, 1.0f, 0.08f}, M::Wood, kOlive * 1.8f);
        k.painted("Cabin wall", {s, y + 0.5f, 0}, {0.08f, 1.0f, 3.46f}, M::Wood, kOlive * 1.8f);
    }
    k.sheet("Roof sheet", {0, y + 2.45f, 0}, {4.4f, 0.10f, 4.4f}, kOlive * 1.4f);
}

// A mast for the dish. The dish itself turns, so it is drawn on its own as long as the axle stands.
ObjectId buildRadar(Destruction& d, glm::vec3 at) {
    d.site("Radar", at);
    Kit k{d, at};
    constexpr float leg = 1.6f, tall = 8;
    k.ground({4.4f, 0.8f, 4.4f});
    for (float x : {-leg, leg}) for (float z : {-leg, leg}) k.bar("Leg", {x, kFloor + tall * 0.5f, z}, {0.26f, tall, 0.26f}, kPale);
    for (float y : {2.8f, 5.6f}) for (float s : {-leg, leg}) { k.bar("Brace", {0, kFloor + y, s}, {2 * leg - 0.26f, 0.18f, 0.12f}, kPale); k.bar("Brace", {s, kFloor + y, 0}, {0.12f, 0.18f, 2 * leg - 0.26f}, kPale); }
    k.painted("Platform", {0, kFloor + tall + 0.10f, 0}, {4.2f, 0.20f, 4.2f}, M::Steel, kPale, 0, 0.35f);
    ObjectDesc o = Kit::desc("Radar axle", at + glm::vec3(0, kFloor + tall + 0.20f + 0.7f, 0), {0.7f, 1.4f, 0.7f}, M::Steel);
    o.shape = ShapeKind::Cylinder;
    o.fill = 0.3f;
    o.surface = kPaint;
    o.tint = kPale * 0.7f;
    return k.add(o);
}

void addNuke(Physics& p, glm::vec3 at) {
    ObjectDesc o;
    o.name = "Nuclear bomb";
    o.shape = ShapeKind::Cylinder;
    o.size = {0.86f, 2.6f, 0.86f};
    o.mat = M::Steel;
    o.fill = 0.10f;
    o.surface = kPaint;
    o.tint = {0.30f, 0.33f, 0.16f};
    o.blast = 2 * Destruction::kNuclear;
    o.at = {at + glm::vec3(0, 0.432f, 0), glm::angleAxis(kPi * 0.5f, glm::vec3(1, 0, 0))};       // it lies along z
    p.add(o);
}

// ---------------------------------------------------------------- the place

void District::base() {
    Destruction& d = destruction_;
    const Soil grass{0, kWild, {0, 0, 1}}, strip{0, kAsphalt, glm::vec3(0.42f)}, apron{0, -1, {0.74f, 0.74f, 0.71f}}, road{0, kAsphalt, glm::vec3(0.62f)};
    pave({kWest, 352, kGate - 4, kGate + 4, 400, 412, 600, 632, kEast}, {kNorth, kRunway0, kRunway1, kApron, -166, -146, -138, -98, kSouth}, [&](float x, float z) {
        if (z > kRunway0 && z < kRunway1 && x > 352 && x < 632) return strip;
        if (z > kRunway1 && z < kApron && x > 352 && x < 632) return apron;
        if (z > kApron && z < -166 && x > 400) return apron;
        if (std::abs(x - kGate) < 4 && z > kApron) return road;
        if (z > -146 && z < -138 && x > kGate && x < 632) return road;
        return x > 400 && x < 600 && z > -138 && z < -98 && x > 412 ? apron : grass;
    });
    roads_.push_back({{352, kRunway0}, {632, kRunway1}});
    roads_.push_back({{kGate - 4, kApron}, {kGate + 4, kSouth}});
    roads_.push_back({{kGate + 4, -146}, {632, -138}});
    // The two halves of the runway, one for each way.
    const glm::vec3 white(0.80f);
    for (float x = 372; x < 624; x += 9) for (float z : {kStrip, kStrip2}) if (z == kStrip || x < 612) line({x, 0.012f, z}, {4.5f, 0.02f, 0.30f}, white);
    line({492, 0.012f, -258.0f}, {278, 0.02f, 0.25f}, {0.75f, 0.50f, 0.05f});
    for (float z : {kRunway0 + 0.8f, kRunway1 - 0.8f}) line({492, 0.012f, z}, {278, 0.02f, 0.35f}, white);
    for (float x : {356.0f, 628.0f}) for (int i = 0; i < 14; ++i) line({x, 0.012f, -281.0f + 2.95f * f(i)}, {5, 0.02f, 1.2f}, white);
    line({492, 0.012f, -239.4f}, {278, 0.02f, 0.25f}, {0.75f, 0.50f, 0.05f});
    for (float z = -194; z < -84; z += 7) if (std::abs(z + 142) > 6) line({kGate, 0.012f, z}, {0.14f, 0.03f, 2.8f});
    for (float x = 398; x < 630; x += 7) line({x, 0.012f, -142}, {2.8f, 0.03f, 0.14f});
    for (glm::vec2 p : {glm::vec2(362, -214), {378, -214}}) {                               // where the helicopters stand
        for (int i = 0; i < 24; ++i) {
            const float a = kPi / 12 * f(i);
            DrawItem o;
            o.pos = {p.x + 5.4f * std::cos(a), 0.012f, p.y + 5.4f * std::sin(a)};
            o.rot = glm::angleAxis(-a, glm::vec3(0, 1, 0));
            o.size = {0.30f, 0.02f, 1.44f};
            o.surface = kPaint;
            o.tint = white;
            paint_.push_back(o);
        }
        for (float x : {-1.2f, 1.2f}) line({p.x + x, 0.012f, p.y}, {0.5f, 0.02f, 3.4f}, white);
        line({p.x, 0.012f, p.y}, {2.0f, 0.02f, 0.5f}, white);
    }
    // The wall around it. Three metres of concrete nobody gets through, with wire on top.
    auto wall = [&](glm::vec3 at, glm::vec3 size) {
        fixed("Base wall", at, size, M::Concrete, -1, {0.74f, 0.76f, 0.68f});
        fixed("Wire", at + glm::vec3(0, size.y * 0.5f + 0.25f, 0), {std::max(0.12f, size.x - 0.2f), 0.10f, std::max(0.12f, size.z - 0.2f)}, M::Steel, -1, glm::vec3(0.4f));
    };
    wall({(kWest + kEast) * 0.5f, 1.5f, kNorth}, {kEast - kWest, 3, 0.4f});
    wall({(452 + kEast) * 0.5f, 1.5f, kSouth}, {kEast - 452, 3, 0.4f});
    wall({kEast, 1.5f, (kNorth + kSouth) * 0.5f}, {0.4f, 3, kSouth - kNorth});
    for (const auto& h : {glm::vec4(700, -330, 190, 64), {736, -210, 170, 52}, {690, -110, 130, 34}, {560, -370, 200, 58}}) {
        DrawItem o;
        o.mesh = MeshId::Sphere;
        o.pos = {h.x, -4, h.y};
        o.size = {h.z, h.w, h.z * 0.62f};
        o.surface = kWild;
        o.tint = {0, 0, 2};                                    // woods and meadows
        paint_.push_back(o);
    }

    // The gate: a guard house and a barrier that anything can drive through.
    buildBrickHouse(d, "Guard house", {kGate + 11.5f, 0, -90}, 5, 4, -1, {0.85f, 0.88f, 0.75f});
    d.site("Barrier", {kGate, 0, -88}, true);
    {
        Kit k{d, {kGate, 0, -88}};
        k.footing({-5.2f, 0, 0}, {0.8f, 0.5f, 0.8f}, 0.05f);
        k.painted("Barrier post", {-5.2f, 0.60f, 0}, {0.36f, 1.10f, 0.36f}, M::Steel, kYellow, 0, 0.3f);
        for (int i = 0; i < 6; ++i) k.painted("Barrier", {-4.18f + 1.68f * f(i), 1.0f, 0}, {1.68f, 0.14f, 0.10f}, M::Wood, i % 2 ? kWhite : kRed);
        k.footing({5.0f, 0, 0}, {0.8f, 0.5f, 0.8f}, 0.05f);
        k.painted("Barrier post", {5.0f, 0.49f, 0}, {0.24f, 0.88f, 0.24f}, M::Steel, kYellow, 0, 0.3f);
    }

    // Hangars, the tower and the bombs, all beside the apron.
    buildHangar(d, "Hangar 1", {430, 0, -180}, {0.30f, 0.34f, 0.24f});
    buildHangar(d, "Hangar 2", {466, 0, -180}, {0.30f, 0.34f, 0.24f});
    buildHangar(d, "Hangar 3", {502, 0, -180}, {0.36f, 0.38f, 0.38f});
    buildControlTower(d, {534, 0, -184});
    buildBunker(d, "Bomb store", {560, 0, -180});
    buildBunker(d, "Ammunition store", {582, 0, -180});
    for (int i = 0; i < 3; ++i) addNuke(physics_, {556.2f + 3.8f * f(i), kFloor, -178.4f});
    for (int i = 0; i < 6; ++i) drum({577.6f + 0.8f * f(i), kFloor + 0.452f, -177}, true, {0.62f, 0.05f, 0.03f});
    for (int i = 0; i < 4; ++i) pallet({583.0f + 1.6f * f(i % 2), kFloor, -176.6f - 2.2f * f(i / 2)}, i % 3);
    d.site("Fuel depot", {616, 0, -170});
    for (glm::vec2 p : {glm::vec2(612, -176), {623, -176}, {617, -165}}) buildFuelTank(d, {p.x, 0, p.y});
    radar_.axle = buildRadar(d, {622, 0, -214});
    radar_.at = physics_.get(radar_.axle)->curr.pos;

    // Where the soldiers live and work.
    buildFrameHouse(d, {"Headquarters", 5, 2, 3, 4.4f, 0.42f, Facade::Banded, {0.12f, 0.14f, 0.16f}, {0.34f, 0.37f, 0.24f}}, {498, 0, -120}, -1);
    for (int i = 0; i < 3; ++i) { static constexpr const char* names[] = {"Barracks 1", "Barracks 2", "Barracks 3"}; buildBrickHouse(d, names[i], {534 + 21.0f * f(i), 0, -120}, 12, 5, -1, {0.85f, 0.88f, 0.75f}); }
    buildWarehouse(d, {436, 0, -112}, "Tank workshop");
    buildGuardTower(d, "Guard tower 1", {348, 0, -90});
    buildGuardTower(d, "Guard tower 2", {634, 0, -90});
    buildGuardTower(d, "Guard tower 3", {634, 0, -230});
    buildGuardTower(d, "Guard tower 4", {348, 0, -150});

    // Trucks, lights and trees.
    d.site("Army trucks", {590, 0, -132}, true);
    for (int i = 0; i < 3; ++i) addCar(d, {604 + 5.0f * f(i), 0.002f, -122}, false, {}, VehicleKind::RocketTruck);
    addCar(d, {402, 0.002f, -152}, true, {0.20f, 0.23f, 0.13f});
    d.site("Street", {kGate, 0, -130}, true);
    for (float z : {-100.0f, -124.0f, -160.0f, -186.0f}) addStreetLight(d, {kGate - 5, 0, z}, {1, 0, 0});
    d.site("Street", {500, 0, -147}, true);
    for (int i = 0; i < 8; ++i) addStreetLight(d, {412 + 28.0f * f(i), 0, -147}, {0, 0, 1});
    d.site("Base trees", {366, 0, -130}, true);
    for (int i = 0; i < 9; ++i) addPine(d, {354 + 9.0f * f(i % 3) + 2.0f * f(i / 3), 0, -112 - 17.0f * f(i / 3)}, 1.4f + 0.25f * f((i * 5) % 4));
    places_.insert(places_.end(), {{"Military base", {kGate, 0.2f, -83}, 0.0f, 0.05f}, {"Runway", {366, 0.2f, -256}, -1.75f, 0.02f}, {"Hangar 1", {430, 0.2f, -206}, kPi, 0.08f}, {"Control tower", {547, 0.2f, -208}, 2.65f, 0.25f},
                                   {"Bomb store", {560, 0.2f, -190}, kPi, 0.02f}, {"Helicopters", {370, 0.2f, -202}, 0.0f, 0.03f}, {"Tanks", {424, 0.2f, -152}, -1.4f, 0.02f}, {"Headquarters", {498, 0.2f, -142}, kPi, 0.12f}});
}

// What the army leaves outside. All of it can be driven.
void parkMilitary(Garage& g) {
    auto put = [&](VehicleKind k, float x, float z, float yaw) { g.spawn(k, {x, 0.02f, z}, yaw, true); };
    put(VehicleKind::Bomber, 366, kStrip, 0);                // ready to go, each on its own half of the runway
    put(VehicleKind::Jet, 372, kStrip2, 0);
    put(VehicleKind::Bomber, 466, -216, kPi * 0.5f);
    put(VehicleKind::Jet, 430, -214, kPi * 0.5f);
    put(VehicleKind::Jet, 502, -178, kPi * 0.5f);
    put(VehicleKind::Helicopter, 362, -214, 0);
    put(VehicleKind::Helicopter, 378, -214, 0);
    for (int i = 0; i < 3; ++i) put(VehicleKind::Tank, 436 + 9.0f * f(i), -156, kPi * 0.5f);
    put(VehicleKind::Crane, 410, -156, 0);
}

void District::drawRadar(std::vector<DrawItem>& out) const {
    if (radar_.axle == kNoObject || !physics_.get(radar_.axle)) return;
    const glm::vec3 hub = physics_.objects()[radar_.axle].curr.pos + glm::vec3(0, 1.9f, 0);
    for (int i = -3; i <= 3; ++i) {                          // seven panels on a curve
        const float a = 0.22f * f(i);
        const glm::quat q = glm::angleAxis(radar_.turn, glm::vec3(0, 1, 0)), r = q * glm::angleAxis(-a, glm::vec3(0, 1, 0));
        DrawItem o;
        o.rot = r;
        o.pos = hub + q * glm::vec3(4.0f * std::sin(a), 0, 4.0f - 4.0f * std::cos(a));
        o.size = {0.92f, 2.4f - 0.2f * f(std::abs(i)), 0.10f};
        o.surface = kPaint;
        o.tint = kPale;
        out.push_back(o);
    }
    DrawItem o;
    o.pos = hub - glm::vec3(0, 0.8f, 0);
    o.size = {0.3f, 1.2f, 0.3f};
    o.surface = kPaint;
    o.tint = kDark;
    out.push_back(o);
}
} // namespace fr
