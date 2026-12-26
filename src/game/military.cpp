// The Military Base in the desert north of Red Canyon, hidden between rocks, with its gate towards the Dust Hills: a runway, a control tower, a store for
// ammunition, and room for the helicopters and the crane. Its halls and its bunker lie inside the rock, see secret.cpp.
#include "game/city_buildings.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/kit.h"
#include "game/shapes.h"
#include "game/military.h"
#include "game/structures.h"
#include "game/wild_buildings.h"
#include "physics/land.h"
#include <string_view>
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt), kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth);
constexpr float kWest = -324, kEast = 36, kNorth = -500, kSouth = -290, kGate = -20, kLane = -96;      // the track through the Dust Hills comes in at kGate
constexpr float kRunway0 = -494, kRunway1 = -450, kApron = -406, kStrip = -481, kStrip2 = -459, kPi = 3.1415927f;
constexpr float kFloor = 0.15f;                              // of the buildings
const glm::vec3 kGrass(0.40f, 0.56f, 0.22f), kOlive(0.33f, 0.26f, 0.16f), kPale(0.60f, 0.50f, 0.37f), kDark(0.07f, 0.08f, 0.09f), kWhite(0.85f, 0.85f, 0.82f), kRed(0.62f, 0.05f, 0.03f), kYellow(0.80f, 0.52f, 0.04f);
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
    // Every hangar has a roof of its own shape. The ridge follows the building, from the gate to the back.
    const std::string_view own = name;
    const float top = kFloor + tall;
    if (own == "Airport hangar") addRoof(k, Roof::Barrels, {0, top, 0}, 2 * half, bays * bay, 2.4f, paint * 1.15f, true, 3);
    else if (own == "Repair hangar") addRoof(k, Roof::Saw, {0, top, 0}, 2 * half, bays * bay, 3.0f, paint * 1.15f, true, 4);
    else { Kit along = k.at({0, 0, 0}, 1.5707963f); addRoof(along, own == "Hangar 2" ? Roof::Hip : own == "Hangar 3" ? Roof::Saltbox : Roof::Vault, {0, top, 0}, bays * bay, 2 * half, own == "Hangar 2" ? 4.0f : 5.0f, paint * 1.15f, true, bays); }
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
    auto wall = [&](glm::vec3 p, glm::vec3 s) { ObjectDesc o = Kit::desc("Bunker wall", k.place(p), s, M::Concrete); o.tint = {0.80f, 0.62f, 0.42f}; k.add(o); };
    for (int i = 0; i < 3; ++i) for (float x : {-1.0f, 1.0f}) wall({x * (half - t * 0.5f), kFloor + tall * 0.5f, (f(i) - 1) * deep / 3}, {t, tall, deep / 3});
    for (int i = 0; i < 3; ++i) wall({(f(i) - 1) * (2 * half - 2 * t) / 3, kFloor + tall * 0.5f, deep * 0.5f - t * 0.5f}, {(2 * half - 2 * t) / 3, tall, t});
    for (float x : {-1.0f, 1.0f}) wall({x * 3.7f, kFloor + tall * 0.5f, -deep * 0.5f + t * 0.5f}, {2 * (half - t) - 7.4f, tall, t});
    for (float x : {-1.9f, 1.9f}) wall({x, kFloor + tall * 0.5f, 0.2f}, {0.4f, tall, 0.4f});                              // pillars
    wall({0, kFloor + tall + 0.25f, -deep / 3}, {2 * half, 0.5f, deep / 3});
    wall({0, kFloor + tall + 0.25f, 0}, {2 * half, 0.5f, deep / 3});
    wall({0, kFloor + tall + 0.25f, deep / 3}, {2 * half, 0.5f, deep / 3});
    if (std::string_view(name) == "Bomb store") addRoof(k, Roof::Mansard, {0, kFloor + tall + 0.5f, 0}, 2 * half, deep, 1.6f, {0.20f, 0.25f, 0.12f}, false, 3);      // earth and grass
    else for (float x : {-3.0f, 3.0f}) addDome(k, {x, kFloor + tall + 0.5f, 0}, 2.8f, 1.8f, {0.52f, 0.40f, 0.25f}, 4, false);
    k.painted("Warning stripe", {0, kFloor + tall + 0.25f, -deep * 0.5f - 0.03f}, {4.6f, 0.36f, 0.06f}, M::Steel, kYellow, 0, 0.3f);
}

// Four legs and a cabin, to look over the wall.
void buildGuardTower(Destruction& d, const char* name, glm::vec3 at) {
    d.site(name, at);
    Kit k{d, at};
    const int own = std::string_view(name).back() - '1';
    constexpr float leg = 1.4f;
    const float tall = 6 + 0.8f * f(own % 3);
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
    static constexpr Roof roofs[] = {Roof::Pyramid, Roof::Vault, Roof::Shed, Roof::Gable};
    addRoof(k, roofs[own & 3], {0, y + 2.5f, 0}, 4.4f, 4.4f, own == 2 ? 0.9f : 1.6f, kOlive * (1.2f + 0.2f * f(own)), false, 1);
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
    const Soil sand{0, kWild, {1, 0, 0}}, none{-99, 0, {}}, strip{0, kAsphalt, {0.66f, 0.50f, 0.34f}}, apron{0, -1, {0.88f, 0.70f, 0.50f}}, road{0, kAsphalt, {0.86f, 0.70f, 0.52f}};        // sand on everything
    const glm::vec2 rocks(land::kRocksHi.x, land::kRocksLo.y);
    pave({kWest, -292, -244, rocks.x, kLane - 4, kLane + 4, kGate - 4, kGate + 4, -12, kEast}, {kNorth, kRunway0, kRunway1, kApron, rocks.y, -376, -356, -348, land::kMesaLo.y}, [&](float x, float z) {
        if (z > rocks.y && x < rocks.x) return none;         // the table mountain
        if (z > kRunway0 && z < kRunway1 && x > -292 && x < -12) return strip;
        if (z > kRunway1 && z < kApron && x > -292 && x < -12) return apron;
        if (z > kApron && z < -376 && x > -244 && x < -12) return apron;
        if (z > -376 && z < -356 && std::abs(x - kLane) < 4) return road;
        if (std::abs(x - kGate) < 4 && z > -348) return road;
        if (z > -356 && z < -348 && x < -12) return road;
        return x < -44 && z > -348 ? apron : sand;
    });
    roads_.push_back({{-292, kRunway0}, {-12, kRunway1}});
    roads_.push_back({{kLane - 4, -376}, {kLane + 4, -356}});
    roads_.push_back({{kGate - 4, -348}, {kGate + 4, land::kMesaLo.y}});
    roads_.push_back({{rocks.x, -356}, {-12, -348}});
    hills(land::Mesa, kWild, static_cast<int>(Surface::Strata), {1, 0, 0});          // the rocks along the southern border
    street({kGate - 4, land::kMesaLo.y}, {kGate + 4, kSouth}, {0.86f, 0.70f, 0.52f});
    mountain();
    // The two halves of the runway, one for each way.
    const glm::vec3 white(0.80f);
    for (float x = -272; x < -20; x += 9) for (float z : {kStrip, kStrip2}) if (z == kStrip || x < -32) line({x, 0.012f, z}, {4.5f, 0.02f, 0.30f}, white);
    line({-152, 0.012f, -468.0f}, {278, 0.02f, 0.25f}, {0.75f, 0.50f, 0.05f});
    for (float z : {kRunway0 + 0.8f, kRunway1 - 0.8f}) line({268, 0.012f, z}, {278, 0.02f, 0.35f}, white);
    for (float x : {-288.0f, -16.0f}) for (int i = 0; i < 14; ++i) line({x, 0.012f, -491.0f + 2.95f * f(i)}, {5, 0.02f, 1.2f}, white);
    line({-152, 0.012f, -449.4f}, {278, 0.02f, 0.25f}, {0.75f, 0.50f, 0.05f});
    for (float z = -373; z < -357; z += 7) line({kLane, 0.012f, z}, {0.14f, 0.03f, 2.8f});
    for (float z = -341; z < -316; z += 7) line({kGate, 0.012f, z}, {0.14f, 0.03f, 2.8f});
    for (float x = -110; x < -14; x += 7) line({x, 0.012f, -352}, {2.8f, 0.03f, 0.14f});
    for (glm::vec2 p : {glm::vec2(-282, -424), {-266, -424}}) {                               // where the helicopters stand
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
    // The wall around it. Three metres of concrete nobody gets through, with wire on top. In the south the rocks are the wall.
    auto wall = [&](glm::vec3 at, glm::vec3 size) {
        fixed("Base wall", at, size, M::Concrete, -1, {0.84f, 0.64f, 0.44f});
        fixed("Wire", at + glm::vec3(0, size.y * 0.5f + 0.25f, 0), {std::max(0.12f, size.x - 0.2f), 0.10f, std::max(0.12f, size.z - 0.2f)}, M::Steel, -1, glm::vec3(0.4f));
    };
    wall({(kWest + kEast) * 0.5f, 1.5f, kNorth}, {kEast - kWest, 3, 0.4f});
    wall({kWest, 1.5f, (kNorth + rocks.y) * 0.5f}, {0.4f, 3, rocks.y - kNorth});
    wall({kEast, 1.5f, (kNorth + kSouth) * 0.5f}, {0.4f, 3, kSouth - kNorth});
    // The way in: a cleft in the ridge below a net. Behind it a guard house and a barrier that anything can drive through.
    buildBrickHouse(d, "Guard house", {kGate + 11.5f, 0, -322}, 5, 4, -1, {1.0f, 0.82f, 0.60f});
    buildNet(d, "Net over the gate", {kGate + 1.6f, 0, -302.5f}, 5.6f, 6.6f, 4, 4.6f);
    d.site("Barrier", {kGate, 0, -318}, true);
    {
        Kit k{d, {kGate, 0, -318}};
        k.footing({-5.2f, 0, 0}, {0.8f, 0.5f, 0.8f}, 0.05f);
        k.painted("Barrier post", {-5.2f, 0.60f, 0}, {0.36f, 1.10f, 0.36f}, M::Steel, kYellow, 0, 0.3f);
        for (int i = 0; i < 6; ++i) k.painted("Barrier", {-4.18f + 1.68f * f(i), 1.0f, 0}, {1.68f, 0.14f, 0.10f}, M::Wood, i % 2 ? kWhite : kRed);
        k.footing({5.0f, 0, 0}, {0.8f, 0.5f, 0.8f}, 0.05f);
        k.painted("Barrier post", {5.0f, 0.49f, 0}, {0.24f, 0.88f, 0.24f}, M::Steel, kYellow, 0, 0.3f);
    }

    // The tower and the ammunition, beside the rock.
    buildControlTower(d, {-88, 0, -394});
    buildBunker(d, "Ammunition store", {-62, 0, -390});
    for (int i = 0; i < 6; ++i) drum({-66.4f + 0.8f * f(i), kFloor + 0.452f, -387}, true, {0.62f, 0.05f, 0.03f});
    for (int i = 0; i < 4; ++i) pallet({-61.0f + 1.6f * f(i % 2), kFloor, -386.6f - 2.2f * f(i / 2)}, i % 3);
    d.site("Fuel depot", {-28, 0, -380});
    for (glm::vec2 p : {glm::vec2(-32, -386), {-21, -386}, {-27, -375}}) buildFuelTank(d, {p.x, 0, p.y});
    buildNet(d, "Net over the fuel", {-26.5f, 0, -381}, 10.5f, 8.0f, 4, 4.8f);
    buildNet(d, "Net over the jet", {-195, 0, -418}, 7.5f, 5.4f, 4, 4.4f);
    buildNet(d, "Net over the trucks", {-35, 0, -333}, 8.0f, 5.2f, 3, 4.0f);
    radar_.axle = buildRadar(d, {-22, 0, -424});
    radar_.at = physics_.get(radar_.axle)->curr.pos;

    // Where the soldiers live and work.
    buildShape(d, ShapeSpec{.name = "Headquarters", .plan = gridShape(5, 4, {4.4f, 4.4f}, [](int i, int j) { return j < 2 || i == 0 || i == 4; }), .levels = 3, .level = 3.4f, .skin = Skin::Banded, .paint = {0.62f, 0.46f, 0.29f}, .frame = {0.20f, 0.16f, 0.11f}, .there = [](int c, int l) { return l < 2 || c < 10; }, .lift = 7}, {12, 0, -338});      // a U round a yard
    for (int i = 0; i < 3; ++i) { static constexpr const char* names[] = {"Barracks 1", "Barracks 2", "Barracks 3"}; buildBrickHouse(d, names[i], {-98 + 20.0f * f(i), 0, -330}, 12, 5, -1, {1.0f, 0.82f, 0.60f}); }
    buildWarehouse(d, {8, 0, -378}, "Tank workshop");
    buildGuardTower(d, "Guard tower 1", {-306, 0, -414});
    buildGuardTower(d, "Guard tower 2", {28, 0, -320});
    buildGuardTower(d, "Guard tower 3", {-10, 0, -440});
    buildGuardTower(d, "Guard tower 4", {26, 0, -480});

    // Trucks, lights, and what grows in the sand.
    d.site("Army trucks", {-54, 0, -342}, true);
    for (int i = 0; i < 3; ++i) addCar(d, {-40 + 5.0f * f(i), 0.002f, -332}, false, {}, VehicleKind::RocketTruck);
    addCar(d, {-104, 0.002f, -380}, true, {0.40f, 0.31f, 0.18f});
    d.site("Street", {kLane, 0, -366}, true);
    addStreetLight(d, {kLane - 5, 0, -366}, {1, 0, 0});
    d.site("Street", {kGate, 0, -320}, true);
    for (float z : {-328.0f, -342.0f}) addStreetLight(d, {kGate + 5, 0, z}, {-1, 0, 0});
    d.site("Street", {-64, 0, -357}, true);
    for (int i = 0; i < 4; ++i) addStreetLight(d, {-112 + 24.0f * f(i), 0, -357}, {0, 0, 1});
    d.site("Cacti", {-308, 0, -440}, true);
    for (int i = 0; i < 9; ++i) addCactus(d, {-316 + 7.0f * f(i % 3) + 2.0f * f(i / 3), 0, -428 - 17.0f * f(i / 3)}, 1.0f + 0.2f * f((i * 5) % 4), i);
    places_.insert(places_.end(), {{"Military base", {kGate, 0.2f, -293}, 0.0f, 0.05f}, {"Base runway", {-278, 0.2f, -466}, -1.75f, 0.02f}, {"Hangar 1", {-213, 0.2f, -428}, kPi, 0.08f}, {"Control tower", {-75, 0.2f, -418}, 2.65f, 0.25f},
                                   {"Secret bunker", {land::kHalls[1], land::kBunkerFloor + 0.2f, land::kTunnelEnd + 1.5f}, kPi, 0.0f}, {"Helicopters", {-274, 0.2f, -412}, 0.0f, 0.03f}, {"Tanks", {-213, 0.2f, -400}, kPi, 0.0f}, {"Headquarters", {-6, 0.2f, -353}, -2.2f, 0.12f}});
}

// What the army leaves outside. All of it can be driven.
void parkMilitary(Garage& g) {
    auto put = [&](VehicleKind k, float x, float z, float yaw) { g.spawn(k, {x, 0.02f, z}, yaw, true); };
    put(VehicleKind::Bomber, -278, kStrip, 0);                // ready to go, each on its own half of the runway
    put(VehicleKind::Jet, -272, kStrip2, 0);
    put(VehicleKind::Bomber, land::kHalls[1], -382, kPi * 0.5f);          // inside the mountain, with its nose to the gate
    put(VehicleKind::Jet, land::kHalls[2], -384, kPi * 0.5f);
    put(VehicleKind::Jet, -195, -418, kPi * 0.5f);            // under a net
    put(VehicleKind::Helicopter, -282, -424, 0);
    put(VehicleKind::Helicopter, -266, -424, 0);
    for (int i = 0; i < 3; ++i) put(VehicleKind::Tank, land::kHalls[0] - 6.5f + 6.5f * f(i), -386, kPi * 0.5f);
    put(VehicleKind::Crane, -240, -414, 0);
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
