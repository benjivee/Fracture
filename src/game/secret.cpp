// What makes the Military Base a secret one: halls inside the red rock behind gates that look like the cliff, a tunnel down to a bunker with the
// nuclear bombs, a cleft in a ridge as the only way in, and camouflage nets. The rock itself is in physics/land.cpp.
#include "game/district.h"
#include "game/kit.h"
#include "game/military.h"
#include "physics/land.h"
#include <cmath>
#include <string>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kStrata = static_cast<int>(Surface::Strata), kConcrete = static_cast<int>(Surface::Concrete), kHazard = static_cast<int>(Surface::Hazard);
constexpr float kPi = 3.1415927f, kFront = land::kRocksLo.y, kBack = land::kHallBack, kDoor = 9.2f, kLean = 6 / 15.5f, kDoorZ = kFront + 5.4f;     // the cliff: how far it goes back with every metre up; the gates themselves
const glm::vec3 kFrame(0.30f, 0.27f, 0.22f), kYellow(0.80f, 0.52f, 0.04f), kSand(0.52f, 0.41f, 0.26f), kDark(0.07f, 0.08f, 0.09f), kLight(1.0f, 0.93f, 0.80f);
float f(int i) { return static_cast<float>(i); }

// A lamp on a bracket that is bolted to the rock.
void lamp(Kit& k, glm::vec3 at, glm::vec3 size, glm::vec3 tint = kLight, float light = 0.22f) {
    ObjectDesc b = Kit::desc("Bracket", k.place(at + glm::vec3(0, size.y * 0.5f + 0.06f, 0)), {0.3f, 0.12f, 0.3f}, M::Steel);
    k.add(b, true);
    ObjectDesc o = Kit::desc("Lamp", k.place(at), size, M::Glass);
    o.surface = static_cast<int>(Surface::PaintedSmooth);
    o.tint = tint;
    o.fill = 0.2f;
    o.light = light;
    k.add(o);
}

// Ribs of steel, lamps and a travelling crane.
void fitOut(Kit& k, int ribs) {
    constexpr float half = 12.6f, tall = 9.4f;
    const float step = (kBack - kFront - 12) / f(ribs - 1);
    for (int i = 0; i < ribs; ++i) {
        const float z = 9 + step * f(i);
        for (float x : {-half, half}) {
            k.footing({x, 0, z}, {0.7f, 0.5f, 0.7f}, 0.05f);
            k.bar("Rib", {x, 0.05f + tall * 0.5f, z}, {0.34f, tall, 0.34f}, kFrame);
        }
        ObjectDesc o = Kit::desc("Rib", k.place({0, 0.05f + tall - 0.25f, z}), {2 * half - 0.34f, 0.50f, 0.34f}, M::Steel);
        o.fill = 0.16f;
        o.profile = true;
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = kFrame;
        k.add(o);
        for (float x : {-6.5f, 0.0f, 6.5f}) lamp(k, {x, land::kHallHigh - 0.12f, z + step * 0.5f - (i + 1 == ribs ? step : 0)}, {0.5f, 0.16f, 3.0f});
    }
}

// One leaf of a gate: thick steel plates that carry a coat of rock.
void leaf(Kit& k, float x0, float x1, float z) {
    constexpr int rows = 3;
    const int n = std::max(1, static_cast<int>(std::round((x1 - x0) / 2.6f)));
    const float w = (x1 - x0) / f(n), h = (kDoor - 0.1f) / rows;
    k.footing({(x0 + x1) * 0.5f, 0, z}, {x1 - x0, 0.6f, 0.8f}, 0.02f);
    for (int r = 0; r < rows; ++r) for (int i = 0; i < n; ++i) {
        ObjectDesc o = Kit::desc("Blast door", k.place({x0 + w * (f(i) + 0.5f), 0.02f + h * (f(r) + 0.5f), z}), {w, h, 0.45f}, M::Steel);
        o.fill = 0.10f;
        o.surface = kStrata;
        k.add(o);
    }
}
}

// It rests on a small stone of its own and comes loose when something hits it hard enough.
void addBoulder(Kit& k, glm::vec3 at, float size, float turn, int surface, glm::vec3 tint, glm::vec3 to) {
    const glm::quat q = glm::angleAxis(turn, glm::normalize(glm::vec3(0.3f, 1, 0.2f)));
    // The stone lies on the side of `to`, below the rock or in the cliff behind it.
    glm::vec3 side(0), thin(0.5f * size);
    const glm::vec3 way = glm::inverse(q) * to;
    int axis = 0;
    for (int i = 1; i < 3; ++i) if (std::abs(way[i]) > std::abs(way[axis])) axis = i;
    side[axis] = std::copysign(size * 0.5f + 0.06f, way[axis]);
    thin[axis] = 0.12f;
    ObjectDesc b = Kit::desc("Foundation", k.place(at + q * side), thin, M::Stone);
    b.surface = surface;
    b.tint = tint;
    b.at.rot = q;
    k.d.part(b, true);
    ObjectDesc o = Kit::desc("Boulder", k.place(at), glm::vec3(size), M::Stone);
    o.shape = ShapeKind::Rock;
    o.surface = surface;
    o.tint = tint;
    o.at.rot = q;
    k.add(o);
}

// Rows of posts with beams across, camouflage on top, and its edges hanging down on both sides. `at`: the middle on the ground. The rows follow each other along z.
void buildNet(Destruction& d, const char* name, glm::vec3 at, float half, float tall, int bays, float bay) {
    d.site(name, at);
    Kit k{d, at};
    auto Z = [&](int i) { return (f(i) - f(bays) * 0.5f) * bay; };
    for (int i = 0; i <= bays; ++i) {
        for (float x : {-half, half}) { k.footing({x, 0, Z(i)}, {0.7f, 0.6f, 0.7f}, 0.05f); k.bar("Pole", {x, 0.05f + tall * 0.5f, Z(i)}, {0.18f, tall, 0.18f}, kFrame); }
        k.bar("Pole", {0, 0.05f + tall + 0.13f, Z(i)}, {2 * half + 0.18f, 0.26f, 0.18f}, kFrame);
    }
    const int across = std::max(2, static_cast<int>(std::round(half / 1.9f)));
    const float w = (2 * half + 0.18f) / f(across), y = 0.05f + tall + 0.26f + 0.03f;
    auto net = [&](glm::vec3 p, glm::vec3 size, float lean) {
        ObjectDesc o = Kit::desc("Camouflage net", k.place(p), size, M::Plastic);
        o.surface = static_cast<int>(Surface::Net);
        o.tint = {1, 1, 1};
        o.fill = 0.12f;
        o.at.rot = glm::angleAxis(lean, glm::vec3(0, 0, 1));
        k.add(o);
    };
    for (int j = 0; j < bays; ++j) {
        const float z = (Z(j) + Z(j + 1)) * 0.5f;
        for (int i = 0; i < across; ++i) net({-half - 0.09f + w * (f(i) + 0.5f), y, z}, {w, 0.06f, bay}, 0);
        // The edges: one end on the beam, the other free in the air.
        for (float s : {-1.0f, 1.0f}) {
            const float len = 2.6f, lean = 0.62f;
            net({s * (half + 0.09f + 0.5f * len * std::cos(lean)), y - 0.5f * len * std::sin(lean), z}, {len, 0.06f, bay - 0.1f}, -s * lean);
        }
    }
}

// The halls inside the rock. What cannot break is the mountain: its walls, its ceilings and the coats of rock round the gates.
void District::mountain() {
    Destruction& d = destruction_;
    hills(land::Rocks, static_cast<int>(Surface::Wild), kStrata, {1, 0, 0});
    const glm::vec3 grey(0.78f, 0.70f, 0.60f), rock(0.86f);
    d.site("Rocks at the gates", {land::kHalls[1], 0, kFront}, true);
    Kit stones{d, {0, 0, 0}};
    auto boulder = [&](glm::vec3 at, float size, float turn) { addBoulder(stones, at, size, turn, kStrata, glm::vec3(1), at.y > 2 ? glm::vec3(0, 0, 1) : glm::vec3(0, -1, 0)); };
    int dice = 0;
    for (float c : land::kHalls) {
        constexpr float wide = land::kHallHalf, high = land::kHallHigh, thick = 0.8f;
        const bool middle = c == land::kHalls[1];
        // The gate: slabs of rock that lie in the slope of the cliff, with a striped edge behind them that is seen only from close by.
        const glm::quat lean = glm::angleAxis(std::atan(kLean), glm::vec3(1, 0, 0));
        const glm::vec3 out = lean * glm::vec3(0, 0, -1);
        auto slab = [&](float x, float wide2, float y0, float y1, float deep) {
            const float y = (y0 + y1) * 0.5f;
            fixed("Rock gate", glm::vec3(x, y, kFront + kLean * y) - out * (deep * 0.5f - 0.35f), {wide2, (y1 - y0) * std::hypot(1.0f, kLean), deep}, M::Stone, kStrata, rock, lean);
        };
        slab(c, 2 * wide + 4.6f, kDoor, 15.9f, 2.2f);
        fixed("Gate edge", {c, kDoor + 0.45f, kDoorZ}, {2 * wide, 0.9f, 0.7f}, M::Concrete, kConcrete, grey);
        fixed("Gate edge", {c, kDoor + 0.02f, kDoorZ - 0.37f}, {2 * wide, 0.35f, 0.06f}, M::Steel, kHazard);
        for (float s : {-1.0f, 1.0f}) {
            slab(c + s * (wide + 1.15f), 2.3f, -0.4f, kDoor + 0.4f, 3.6f);
            fixed("Gate edge", {c + s * (wide - 0.1f), kDoor * 0.5f, kDoorZ - 0.8f}, {0.24f, kDoor, 0.5f}, M::Steel, kHazard);
            boulder({c + s * (wide + 3.0f), 0.8f, kFront - 0.4f}, 4.6f, f(dice++) * 1.7f);
            boulder({c + s * (wide + 1.2f), 4.6f + f(dice % 3), kFront + 2.3f}, 3.4f, f(dice) * 2.3f);
            boulder({c + s * (wide - 0.7f), kDoor + 0.4f, kFront + 3.6f}, 3.8f + 0.5f * f(dice % 2), f(dice) * 1.9f);
            boulder({c + s * (wide * 0.4f + f(dice % 4)), 15.6f, kFront + 6.4f}, 4.8f, f(dice) * 0.9f);
        }
        // The hall behind it.
        const float z0 = kFront + 3.9f, z = (z0 + kBack) * 0.5f, len = kBack - z0;
        fixed("Hall floor", {c, -0.5f, (kFront + 6 + kBack) * 0.5f}, {2 * wide + 2 * thick, 1, kBack - kFront - 6}, M::Concrete, kConcrete, grey);
        for (float s : {-1.0f, 1.0f}) {
            fixed("Hall wall", {c + s * (wide + thick * 0.5f), high * 0.5f, z}, {thick, high, len}, M::Stone, kStrata, rock);
            fixed("Hall wall", {c + s * (wide - 0.05f), 0.6f, z}, {0.12f, 1.2f, len}, M::Concrete, kConcrete, grey);
        }
        fixed("Hall ceiling", {c, high + thick * 0.5f, z + 0.4f}, {2 * wide + 2 * thick, thick, len - 0.8f}, M::Stone, kStrata, rock);
        if (!middle) fixed("Hall wall", {c, high * 0.5f, kBack + thick * 0.5f}, {2 * wide + 2 * thick, high, thick}, M::Stone, kStrata, rock);
        else {
            constexpr float t = land::kTunnelHalf;
            for (float s : {-1.0f, 1.0f}) fixed("Hall wall", {c + s * (wide + thick + t) * 0.5f, high * 0.5f, kBack + thick * 0.5f}, {wide + thick - t, high, thick}, M::Stone, kStrata, rock);
            fixed("Hall wall", {c, (high + 4.8f) * 0.5f, kBack + thick * 0.5f}, {2 * t, high - 4.8f, thick}, M::Stone, kStrata, rock);
            for (float s : {-1.0f, 1.0f}) fixed("Gate edge", {c + s * (t + 0.2f), 2.4f, kBack - 0.04f}, {0.4f, 4.8f, 0.1f}, M::Steel, kHazard);
            fixed("Gate edge", {c, 5.0f, kBack - 0.04f}, {2 * t + 0.8f, 0.4f, 0.1f}, M::Steel, kHazard);
        }
        // Paint on the floor: where the wheels go.
        auto mark = [&](glm::vec3 at, glm::vec3 size) { line(at, size, kYellow); paint_.back().glow = -1.25f; };
        for (float s : {-1.0f, 1.0f}) mark({c + s * 9.4f, 0.012f, z}, {0.16f, 0.03f, len - 4});
        for (float q = z0 + 2; q < kBack - 4; q += 4) mark({c, 0.012f, q}, {0.16f, 0.03f, 2});
    }

    // Down to the bunker.
    const float c = land::kHalls[1];
    {
        using namespace land;
        const float run = kTunnelEnd - kBack, slope = std::atan2(-kBunkerFloor, run), len = std::hypot(run, kBunkerFloor), mid = (kBack + kTunnelEnd) * 0.5f;
        const glm::quat down = glm::angleAxis(slope, glm::vec3(1, 0, 0));
        const glm::vec3 up = down * glm::vec3(0, 1, 0);
        fixed("Hall floor", glm::vec3(c, kBunkerFloor * 0.5f, mid) - up * 0.4f, {2 * kTunnelHalf + 1.2f, 0.8f, len + 0.2f}, M::Concrete, kConcrete, grey, down);
        fixed("Hall ceiling", glm::vec3(c, kBunkerFloor * 0.5f + 4.9f, mid) + up * 0.4f, {2 * kTunnelHalf + 1.2f, 0.8f, len}, M::Concrete, kConcrete, grey, down);
        for (float s : {-1.0f, 1.0f}) fixed("Hall wall", {c + s * (kTunnelHalf + 0.3f), -0.5f, mid + 0.4f}, {0.6f, 12.4f, run}, M::Concrete, kConcrete, grey);
        const float z = (kTunnelEnd + kBunkerBack) * 0.5f, deep = kBunkerBack - kTunnelEnd, y = kBunkerFloor, top = -0.4f, thick = 0.8f, all = 2 * kBunkerHalf + 2 * thick;
        fixed("Hall floor", {c, y - 0.5f, z}, {all, 1, deep + 2 * thick}, M::Concrete, kConcrete, grey);
        fixed("Hall ceiling", {c, top + thick * 0.5f, z}, {all, thick, deep + 2 * thick}, M::Concrete, kConcrete, grey);
        for (float s : {-1.0f, 1.0f}) {
            fixed("Hall wall", {c + s * (kBunkerHalf + thick * 0.5f), (y + top) * 0.5f, z}, {thick, top - y, deep}, M::Concrete, kConcrete, grey);
            fixed("Hall wall", {c + s * (kBunkerHalf + thick + kTunnelHalf) * 0.5f, (y + top) * 0.5f, kTunnelEnd - thick * 0.5f}, {kBunkerHalf + thick - kTunnelHalf, top - y, thick}, M::Concrete, kConcrete, grey);
            fixed("Gate edge", {c + s * (kTunnelHalf + 0.2f), y + 2.45f, kTunnelEnd + 0.03f}, {0.4f, 4.9f, 0.1f}, M::Steel, kHazard);
        }
        fixed("Hall wall", {c, (y + top) * 0.5f, kBunkerBack + thick * 0.5f}, {all, top - y, thick}, M::Concrete, kConcrete, grey);
        // The round door stands open.
        d.site("Vault door", {c, y, kTunnelEnd}, true);
        Kit k{d, {c - kTunnelHalf - 1.4f, y, kTunnelEnd + 2.5f}};
        k.footing({0, 0, 0}, {1.2f, 0.4f, 1.2f}, 0.05f);
        const glm::quat open = glm::angleAxis(1.15f, glm::vec3(0, 1, 0)) * glm::angleAxis(kPi * 0.5f, glm::vec3(1, 0, 0));
        auto round = [&](const char* name, glm::vec3 at, glm::vec3 size, glm::vec3 tint, int surface) {
            ObjectDesc o = Kit::desc(name, k.place(glm::vec3(0, 2.45f, 0) + open * at), size, M::Steel);
            o.shape = ShapeKind::Cylinder;
            o.surface = surface;
            o.tint = tint;
            o.fill = 0.5f;
            o.at.rot = open;
            k.add(o);
        };
        round("Vault door", {0, 0, 0}, {4.8f, 0.7f, 4.8f}, glm::vec3(0.75f), static_cast<int>(Surface::Steel));
        for (int i = 0; i < 8; ++i) {                        // its bolts, and the wheel
            const float a = kPi * 0.25f * f(i);
            round("Bolt", {1.85f * std::cos(a), 0.42f, 1.85f * std::sin(a)}, {0.42f, 0.16f, 0.42f}, glm::vec3(0.45f), static_cast<int>(Surface::Steel));
        }
        round("Wheel of the door", {0, 0.46f, 0}, {1.3f, 0.24f, 1.3f}, {0.62f, 0.05f, 0.03f}, static_cast<int>(Surface::PaintedSmooth));
    }

    // What stands in the halls. All of this breaks.
    static constexpr const char* names[] = {"Hangar 1", "Hangar 2", "Hangar 3"};
    for (int i = 0; i < 3; ++i) {
        const glm::vec3 at(land::kHalls[i], 0, kFront);
        d.site(names[i], at + glm::vec3(0, 0, 20));
        Kit k{d, at};
        fitOut(k, 5);
        if (i == 0) { leaf(k, -12.8f, -6.6f, 5.4f); leaf(k, 6.6f, 12.8f, 5.4f); }
        if (i == 2) { leaf(k, -12.8f, -8.0f, 5.4f); leaf(k, 8.0f, 12.8f, 5.4f); }
        for (float s : {-1.0f, 1.0f}) for (int j = 0; j < 3; ++j) {                    // benches and shelves along the walls
            const float x = s * 11.6f, z = 15.2f + 7.2f * f(j);
            k.footing({x, 0, z}, {1.0f, 0.3f, 3.0f}, 0.02f);
            if ((j + i) % 2) {
                for (float q : {-1.4f, 1.4f}) k.painted("Cupboard", {x, 1.02f, z + q * 0.5f}, {0.7f, 2.0f, 1.3f}, M::Steel, kSand * (0.8f + 0.1f * f(j)), 0, 0.05f);
            } else {
                for (float q : {-1.3f, 1.3f}) k.part("Bench leg", {x, 0.44f, z + q}, {0.7f, 0.84f, 0.10f}, M::Wood);
                k.part("Bench", {x, 0.90f, z}, {0.9f, 0.08f, 2.9f}, M::Wood);
                k.painted("Tool box", {x, 1.09f, z - 0.6f}, {0.4f, 0.30f, 0.7f}, M::Steel, {0.62f, 0.05f, 0.03f}, 0, 0.2f);
            }
        }
    }
    for (int i = 0; i < 5; ++i) drum({land::kHalls[2] - 10.6f + 0.8f * f(i), 0.452f, kBack - 1.2f}, i % 2, i % 2 ? glm::vec3(0.62f, 0.05f, 0.03f) : kSand);
    for (int i = 0; i < 3; ++i) { pallet({land::kHalls[0] - 6.0f + 6.0f * f(i), 0, kBack - 2.6f}, i % 2 ? 3 : 0); pallet({land::kHalls[2] + 1.0f + 4.0f * f(i), 0, kBack - 2.4f}, i % 2 ? 0 : 2); }

    // The bunker: six bombs in their cradles, and the desk they are watched from.
    const glm::vec3 floor(c, land::kBunkerFloor, (land::kTunnelEnd + land::kBunkerBack) * 0.5f);
    d.site("Bomb store", floor);
    Kit k{d, floor};
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 p(i < 3 ? -6.0f : 6.0f, 0, -1.2f + 3.9f * f(i % 3));
        k.footing(p, {1.5f, 0.4f, 2.4f}, 0.04f);
        for (float s : {-0.62f, 0.62f}) k.painted("Cradle", p + glm::vec3(s, 0.04f + 0.24f, 0), {0.16f, 0.48f, 2.2f}, M::Steel, kYellow, 0, 0.4f);
        addNuke(physics_, floor + p + glm::vec3(0, 0.05f, 0));
        k.footing(p + glm::vec3(0, 0, -1.9f), {0.3f, 0.3f, 0.3f}, 0.03f);
        k.bar("Post", p + glm::vec3(0, 0.03f + 0.5f, -1.9f), {0.10f, 1.0f, 0.10f}, kYellow);
        ObjectDesc o = Kit::desc("Warning sign", k.place(p + glm::vec3(0, 1.23f, -1.9f)), {0.7f, 0.4f, 0.06f}, M::Steel);
        o.surface = kHazard;
        o.fill = 0.2f;
        k.add(o);
    }
    for (float x : {-9.0f, -3.0f, 3.0f, 9.0f}) for (float z : {-7.0f, 0.0f, 7.0f}) lamp(k, {x, 5.6f - 0.09f, z}, {0.4f, 0.14f, 2.4f}, z == 0 ? kLight : glm::vec3(1.0f, 0.88f, 0.70f), 0.16f);
    for (float s : {-1.0f, 1.0f}) lamp(k, {s * 4.9f, 5.05f, -11.85f}, {0.5f, 0.24f, 0.24f}, {1.0f, 0.06f, 0.03f}, 0.30f);
    for (int i = 0; i < 4; ++i) {                            // desks with screens along the eastern wall, by the way in
        const float z = -9.2f + 2.1f * f(i), x = 11.4f;
        k.footing({x, 0, z}, {1.4f, 0.3f, 2.0f}, 0.03f);
        k.painted("Control desk", {x, 0.03f + 0.45f, z}, {1.1f, 0.9f, 2.0f}, M::Steel, kSand * 0.8f, 0, 0.1f);
        k.painted("Screen", {x + 0.3f, 0.93f + 0.40f, z}, {0.12f, 0.8f, 1.5f}, M::Plastic, i % 2 ? glm::vec3(0.10f, 0.55f, 0.22f) : glm::vec3(0.10f, 0.32f, 0.62f), 0.10f, 0.3f);
    }
    k.footing({-8.2f, 0, 11.4f}, {7.2f, 0.3f, 0.8f}, 0.02f);
    for (int i = 0; i < 5; ++i) k.painted("Cupboard", {-11.0f + 1.4f * f(i), 1.02f, 11.4f}, {1.3f, 2.0f, 0.7f}, M::Steel, kDark * 3.0f, 0, 0.05f);
    // Lamps down the tunnel belong to the bunker.
    for (int i = 0; i < 5; ++i) {
        const float z = -34.0f + 5.0f * f(i), y = 6.0f * (-12.0f - z) / 24.0f;
        lamp(k, {0, y + 4.55f, z}, {1.6f, 0.14f, 0.4f}, kLight, 0.18f);
    }
}
} // namespace fr
