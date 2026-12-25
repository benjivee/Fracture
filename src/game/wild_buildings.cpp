#include "game/wild_buildings.h"
#include "game/kit.h"
#include "game/shapes.h"
#include "physics/land.h"
#include <cmath>
#include <algorithm>
#include <string_view>
#include <vector>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kBase = 0.15f, kPi = 3.1415927f;
constexpr int kPaint = static_cast<int>(Surface::PaintedSmooth), kDirt = static_cast<int>(Surface::Dirt);
float f(int i) { return static_cast<float>(i); }
float mid(int i, int n) { return f(i) - f(n - 1) * 0.5f; }
}

// Blocks of concrete as wide as one square of the water, thick at the foot and thin at the crest. The lowest ones stand on the rock.
int buildDam(Destruction& d) {
    const glm::vec3 at(land::kRiver, 0, land::kDam);
    const int site = d.site("Canyon dam", at);
    Kit k{d, at};
    constexpr int kAcross = 20, kRows = 6;
    constexpr float wide = 3, tall = 3.2f;
    auto ground = [&](int i) { return i < 2 || i >= kAcross - 2 ? tall * 2 : 0.0f; };       // steps cut into the cliffs
    for (int i = 0; i < kAcross; ++i) {
        const float low = ground(i), x = mid(i, kAcross) * wide;
        ObjectDesc o = Kit::desc("Dam foot", at + glm::vec3(x, low * 0.5f - 0.5f, 0), {wide, 1 + low, 7}, M::Concrete);
        k.add(o, true);
    }
    for (int r = 0; r < kRows; ++r) for (int i = 0; i < kAcross; ++i) {
        const float y = tall * f(r);
        if (y < ground(i) - 0.1f) continue;
        const float thick = 6.0f - 0.65f * f(r);
        ObjectDesc o = Kit::desc("Dam block", at + glm::vec3(mid(i, kAcross) * wide, y + tall * 0.5f, 0), {wide, tall, thick}, M::Concrete);
        o.tint = glm::vec3(0.93f + 0.05f * f((i * 7 + r * 3) % 3));
        o.word = Kit::slant(0, 0, 0.325f / thick, 0.325f / thick);              // one long slope, no steps
        k.add(o);
    }
    const float top = tall * f(kRows);
    for (int i = 0; i < kAcross / 2; ++i) k.part("Walkway", {mid(i, kAcross / 2) * 2 * wide, top + 0.15f, 0}, {2 * wide, 0.3f, 4.4f}, M::Concrete);
    for (float z : {-2.1f, 2.1f}) for (int i = 0; i < kAcross / 2; ++i) k.painted("Railing", {mid(i, kAcross / 2) * 2 * wide, top + 0.3f + 0.5f, z}, {2 * wide - 0.1f, 1.0f, 0.06f}, M::Steel, {0.75f, 0.50f, 0.05f}, 0, 0.10f);
    // Two small towers with the machines that lift the gates.
    for (float x : {-9.0f, 9.0f}) {
        for (float s : {-1.0f, 1.0f}) { k.part("Gate tower", {x + s * 1.35f, top + 0.3f + 1.3f, 0}, {0.3f, 2.6f, 3}, M::Concrete); k.part("Gate tower", {x, top + 0.3f + 1.3f, s * 1.35f}, {2.4f, 2.6f, 0.3f}, M::Concrete); }
        k.course("Tower roof", {x, top + 2.9f + 0.12f, 0}, {3.4f, 0.24f, 3.4f}, {2.4f, 2.4f}, M::Concrete, {0.45f, 0.13f, 0.06f});
    }
    return site;
}

void buildPowerHouse(Destruction& d, glm::vec3 at) {
    d.site("Power house", at);
    Kit k{d, at};
    constexpr float L = 14, D = 8, H = 5, t = 0.35f;
    constexpr int n = 4;
    k.ground({L + 1, 0.8f, D + 1});
    const float bay = L / n;
    for (int i = 0; i < n; ++i) for (float z : {-1.0f, 1.0f}) {
        const float x = mid(i, n) * bay;
        if (z < 0 && i == 1) { k.part("Wall", {x, kBase + 4.1f, z * (D - t) * 0.5f}, {bay, 1.8f, t}, M::Concrete); continue; }       // the gate
        k.part("Wall", {x, kBase + 0.8f, z * (D - t) * 0.5f}, {bay, 1.6f, t}, M::Concrete);
        for (float s : {-1.0f, 1.0f}) k.part("Wall", {x + s * (bay * 0.5f - 0.35f), kBase + 2.6f, z * (D - t) * 0.5f}, {0.7f, 2.0f, t}, M::Concrete);
        k.part("Window", {x, kBase + 2.6f, z * (D - t) * 0.5f}, {bay - 1.4f, 2.0f, 0.04f}, M::Glass);
        k.part("Wall", {x, kBase + 4.3f, z * (D - t) * 0.5f}, {bay, 1.4f, t}, M::Concrete);
    }
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.part("Wall", {x * (L - t) * 0.5f, kBase + H * 0.5f, z * (D - 2 * t) * 0.25f}, {t, H, (D - 2 * t) * 0.5f}, M::Concrete);
    for (int i = 0; i <= n; ++i) k.bar("Beam", {(f(i) - n * 0.5f) * (bay - 0.05f), kBase + H + 0.2f, 0}, {0.2f, 0.4f, D}, {0.25f, 0.27f, 0.28f});
    for (int i = 0; i < n; ++i) for (float z : {-1.0f, 1.0f}) k.part("Roof slab", {mid(i, n) * bay, kBase + H + 0.4f + 0.09f, z * D * 0.25f}, {bay, 0.18f, D * 0.5f}, M::Concrete);
    addRoof(k, Roof::Barrels, {0, kBase + H + 0.58f, 0}, L, D, 1.3f, {0.24f, 0.42f, 0.46f}, true, n);
    for (float x : {-3.6f, 3.6f}) {                          // the turbines
        ObjectDesc o = Kit::desc("Turbine", at + glm::vec3(x, kBase + 0.9f, 0.6f), {2.6f, 1.8f, 2.6f}, M::Steel);
        o.shape = ShapeKind::Cylinder;
        o.fill = 0.4f;
        o.surface = kPaint;
        o.tint = {0.08f, 0.26f, 0.44f};
        k.add(o);
    }
}

// Thick walls of clay bricks under a flat roof on round beams that stick out at the front.
// What makes one clay house different from the next: how much of it has a second storey, domes, a round tower, a porch and roofs of other shapes.
namespace {
struct Clay { const char* name; int from, count; std::vector<int> domes; int tower; bool porch; Roof roof; float high; };      // the upper storey: `count` bays from bay `from`; tower: 0 none, -1 left, 1 right
const Clay& clayOf(std::string_view name) {
    static const Clay all[] = {
        {"", 0, 99, {}, 0, false, Roof::None, 0},
        {"Town hall of clay", 1, 3, {0, 4}, 0, true, Roof::None, 0}, {"Saloon", 0, 99, {}, 0, true, Roof::Saltbox, 1.8f}, {"Trading post", 0, 99, {3}, -1, false, Roof::None, 0},
        {"Clay house 1", 0, 99, {1}, 0, false, Roof::None, 0}, {"Clay house 2", 0, 2, {}, 0, false, Roof::None, 0}, {"Clay house 3", 0, 99, {}, 0, false, Roof::Vault, 1.9f},
        {"Clay house 4", 0, 99, {}, 1, false, Roof::None, 0}, {"Clay house 5", 0, 99, {0, 1, 2, 3}, 0, false, Roof::None, 0}, {"Canyon hotel", 2, 4, {1}, 1, true, Roof::None, 0},
        {"Clay house 6", 0, 99, {}, 0, false, Roof::Barrels, 1.2f}, {"Clay house 7", 2, 1, {0}, 0, false, Roof::None, 0}, {"Desert school", 2, 1, {}, 0, false, Roof::Pyramid, 2.2f},
        {"Ranch", 0, 99, {}, 0, true, Roof::Hip, 2.0f}, {"Ranch barn", 0, 99, {}, 0, false, Roof::Shed, 1.9f}};
    for (const Clay& c : all) if (name == c.name) return c;
    return all[0];
}
}
void buildAdobe(Destruction& d, const char* name, glm::vec3 at, int wide, int deep, int storeys, float front, glm::vec3 clay) {
    d.site(name, at);
    Kit k{d, at, front};
    const Clay& own = clayOf(name);
    constexpr float bay = 2.4f, H = 2.9f, t = 0.42f, storey = H + 0.46f;
    const float L = bay * f(wide), D = bay * f(deep);
    const glm::vec3 smooth = clay * glm::vec3(0.40f, 0.36f, 0.32f), tiles(0.44f, 0.19f, 0.10f);
    k.ground({L + 0.8f, 0.7f, D + 0.8f});
    auto mud = [&](const char* n, glm::vec3 p, glm::vec3 s, M m = M::Brick) { ObjectDesc o = Kit::desc(n, k.place(p), s, m); o.surface = kDirt; o.tint = clay; return k.add(o); };
    auto on = [&](int i, int s) { return i >= 0 && i < wide && s < storeys && (s == 0 || (i >= own.from && i < own.from + own.count)); };
    auto edge = [&](int i) { return (f(i) - f(wide) * 0.5f) * bay; };
    for (int s = 0; s < storeys; ++s) {
        float y = kBase + storey * f(s);
        for (int i = 0; i < wide; ++i) if (on(i, s)) for (float z : {-1.0f, 1.0f}) {
            const float x = mid(i, wide) * bay, zz = z * (D - t) * 0.5f;
            const bool door = z < 0 && !s && i == wide / 2, window = !door && (i + s) % 2 == (z < 0 ? (wide / 2 + 1) % 2 : 0);
            if (!door && !window) { mud("Clay wall", {x, y + H * 0.5f, zz}, {bay, H, t}); continue; }
            for (float e : {-1.0f, 1.0f}) mud("Clay wall", {x + e * (bay * 0.5f - 0.32f), y + 1.15f, zz}, {0.64f, 2.3f, t});
            k.part("Lintel", {x, y + 2.3f + 0.12f, zz}, {bay, 0.24f, t}, M::Wood);
            mud("Clay wall", {x, y + 2.54f + (H - 2.54f) * 0.5f, zz}, {bay, H - 2.54f, t}, M::Concrete);         // bricks alone cannot span a window
            if (window) { mud("Clay wall", {x, y + 0.45f, zz}, {bay - 1.28f, 0.9f, t}); k.part("Window", {x, y + 0.9f + 0.7f, zz}, {bay - 1.28f, 1.4f, 0.03f}, M::Glass); }
        }
        // The walls across: at the ends, and below the ends of what stands on top, there with a way through.
        for (int i = 0; i <= wide; ++i) {
            const bool end = on(i - 1, s) != on(i, s), under = !end && on(i, s) && on(i - 1, s + 1) != on(i, s + 1);
            if (!end && !under) continue;
            const float x = edge(i) + (end ? (on(i, s) ? 0.5f : -0.5f) * t : (on(i, s + 1) ? 0.5f : -0.5f) * t), room = (D - 2 * t) / f(deep);
            for (int j = 0; j < deep; ++j) {
                const float z = mid(j, deep) * room;
                if (!under || j != deep / 2) { mud("Clay wall", {x, y + H * 0.5f, z}, {t, H, room}); continue; }
                k.part("Lintel", {x, y + 2.3f + 0.12f, z}, {t, 0.24f, room}, M::Wood);
                for (float e : {-1.0f, 1.0f}) mud("Clay wall", {x, y + 1.15f, z + e * (room * 0.5f - 0.25f)}, {t, 2.3f, 0.5f});
                mud("Clay wall", {x, y + 2.54f + (H - 2.54f) * 0.5f, z}, {t, H - 2.54f, room}, M::Concrete);
            }
        }
        y += H;
        const int beams = wide * 2;
        for (int i = 0; i <= beams; ++i) {
            if (!on(std::min(i / 2, wide - 1), s) && !(i % 2 == 0 && on(i / 2 - 1, s))) continue;
            const float inset = (f(i) - f(beams) * 0.5f) * (L - 0.3f) / f(beams), side = i % 2 ? 0 : on(i / 2, s) ? (on(i / 2 - 1, s) ? 0 : 0.15f) : -0.15f;
            ObjectDesc o = Kit::desc("Roof beam", k.place({i == 0 || i == beams ? inset : edge(0) + f(i) * bay * 0.5f + side, y + 0.13f, -0.35f}), {0.24f, 0.26f, D + 0.7f}, M::Wood);
            o.tint = {0.62f, 0.44f, 0.30f};
            k.add(o);
        }
        const float roof = y + 0.46f;
        for (int i = 0; i < wide; ++i) if (on(i, s)) {
            const bool covered = on(i, s + 1);
            for (int j = 0; j < deep; ++j) mud(covered ? "Clay floor" : "Clay roof", {mid(i, wide) * bay, y + 0.26f + 0.10f, mid(j, deep) * bay}, {bay, 0.20f, bay}, M::Wood);     // earth on boards
            if (covered || (own.roof != Roof::None && s + 1 == storeys)) continue;
            // A low wall around what is roof.
            const float low = i % 2 ? 0.0f : 0.2f;
            for (float z : {-1.0f, 1.0f}) mud("Parapet", {mid(i, wide) * bay, roof + 0.25f + low * 0.5f, z * (D - 0.3f) * 0.5f}, {bay, 0.5f + low, 0.3f});
            for (int e : {-1, 1}) if (!on(i + e, s)) for (int j = 0; j < deep; ++j) mud("Parapet", {mid(i, wide) * bay + f(e) * (bay * 0.5f - 0.15f), roof + 0.25f, mid(j, deep) * (D - 0.6f) / f(deep)}, {0.3f, 0.5f, (D - 0.6f) / f(deep)});
        }
        if (own.roof != Roof::None && s + 1 == storeys) {
            const int first = s ? own.from : 0, count = s ? std::min(own.count, wide - own.from) : wide;
            addRoof(k, own.roof, {(edge(first) + edge(first + count)) * 0.5f, roof, 0}, bay * f(count) + 0.3f, D + 0.3f, own.high, tiles, false, std::max(1, count / 2));
        }
    }
    auto roofAt = [&](int i) { int s = 0; while (on(i, s + 1)) ++s; return kBase + storey * f(s + 1); };
    for (int i : own.domes) {
        const glm::vec3 p(mid(i, wide) * bay, roofAt(i), 0);
        k.drum("Drum", p, 1.0f, 1.0f, 0.5f, M::Concrete, smooth * 1.05f, 0.10f);
        addDome(k, p + glm::vec3(0, 0.5f, 0), 1.0f, 1.0f, smooth * 1.15f, 4, false);
    }
    if (own.tower) {                                         // round, on a footing of its own, a little higher than the house
        const float r = 1.35f, x = f(own.tower) * (L * 0.5f + r + 0.06f), z = -D * 0.5f + r, high = storey * f(storeys) + 1.5f;
        const int rings = storeys * 2 + 1;
        k.footing({x, 0, z}, {2 * r + 0.4f, 0.7f, 2 * r + 0.4f}, kBase);
        for (int i = 0; i < rings; ++i) k.drum("Clay tower", {x, kBase + high * f(i) / f(rings), z}, r - 0.03f * f(i), r - 0.03f * f(i + 1), high / f(rings), M::Brick, smooth * (i % 2 ? 0.96f : 1.0f), 0.35f);
        if (own.porch) addCone(k, {x, kBase + high, z}, r + 0.15f, 1.9f, tiles, 2); else addDome(k, {x, kBase + high, z}, r - 0.1f, 1.2f, smooth * 1.15f, 4);
    }
    if (own.porch) {                                         // posts, a beam and boards along the front
        const float z = -D * 0.5f - 2.0f;
        k.footing({0, 0, z}, {L, 0.5f, 0.6f}, kBase);
        const ObjectDesc wood = Kit::desc("Post", {}, glm::vec3(1), M::Wood);
        for (int i = 0; i <= wide; ++i) { ObjectDesc o = wood; o.at.pos = k.place({edge(i) + (i == 0 ? 0.12f : i == wide ? -0.12f : 0), kBase + 1.2f, z}); o.size = {0.2f, 2.4f, 0.2f}; k.add(o); }
        for (int i = 0; i < wide; ++i) k.part("Beam", {mid(i, wide) * bay, kBase + 2.5f, z}, {bay, 0.2f, 0.2f}, M::Wood);
        for (int i = 0; i < wide; ++i) k.part("Porch roof", {mid(i, wide) * bay, kBase + 2.65f, z + 0.88f}, {bay, 0.1f, 2.2f}, M::Wood);
    }
}

void buildRoadBridge(Destruction& d, const char* name, glm::vec3 at, float span, float floor) {
    d.site(name, at);
    Kit k{d, at};
    constexpr int n = 4;
    const float bay = span / n;
    for (int i = 0; i <= n; ++i) k.add(Kit::desc("Bridge pier", at + glm::vec3((f(i) - n * 0.5f) * bay, (floor - 1.5f) * 0.5f, 0), {1.2f, -0.5f - floor + 1.0f, 8.4f}, M::Concrete), true);
    for (int i = 0; i < n; ++i) for (int q = 0; q < 4; ++q) k.part("Bridge deck", {mid(i, n) * bay, -0.25f, (f(q) - 1.5f) * 2.1f}, {bay, 0.5f, 2.1f}, M::Concrete);
    for (float z : {-1.0f, 1.0f}) for (int i = 0; i < n * 2; ++i) k.painted("Railing", {mid(i, n * 2) * bay * 0.5f, 0.5f, z * 4.05f}, {bay * 0.5f - 0.06f, 1.0f, 0.10f}, M::Steel, {0.55f, 0.16f, 0.06f}, 0, 0.25f);
}

void buildRockArch(Destruction& d, glm::vec3 at) {
    d.site("Rock arch", at);
    Kit k{d, at};
    auto rock = [&](glm::vec3 p, glm::vec3 s, float shade) { ObjectDesc o = Kit::desc("Red rock", at + p, s, M::Stone); o.surface = kDirt; o.tint = glm::vec3(1.05f, 0.50f, 0.28f) * shade; return k.add(o); };
    for (float z : {-1.0f, 1.0f}) {
        k.add(Kit::desc("Foundation", at + glm::vec3(0, -0.4f, z * 8), {5, 1, 5}, M::Concrete), true);
        for (int r = 0; r < 4; ++r) rock({0.2f * f(r % 2), 0.1f + 1.8f * (f(r) + 0.5f), z * (8 - 0.45f * f(r))}, {4.4f - 0.3f * f(r), 1.8f, 4.2f - 0.1f * f(r)}, 0.9f + 0.08f * f(r % 3));
    }
    for (int i = 0; i < 3; ++i) rock({0, 7.3f + 1.1f, mid(i, 3) * 5.6f}, {3.6f - 0.3f * f(i % 2), 2.2f, 5.6f}, 0.95f + 0.07f * f(i));
    rock({0, 9.5f + 0.7f, 0.8f}, {2.8f, 1.4f, 8}, 1.08f);
}

void addCactus(Destruction& d, glm::vec3 at, float size, int kind) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {0.9f, 0.6f, 0.9f}, 0.02f);
    const glm::vec3 green(0.10f, 0.24f, 0.07f);
    auto stem = [&](glm::vec3 p, glm::vec3 s, bool lying) {
        ObjectDesc o = Kit::desc("Cactus", at + p * size, s * size, M::Wood);
        o.shape = ShapeKind::Cylinder;
        o.surface = static_cast<int>(Surface::Fabric);
        o.tint = green;
        o.fill = 0.8f;
        if (lying) o.at.rot = glm::angleAxis(kPi * 0.5f, glm::vec3(0, 0, 1));
        return k.add(o);
    };
    const ObjectId trunk = stem({0, 1.7f, 0}, {0.55f, 3.38f, 0.55f}, false);
    for (float s : {-1.0f, 1.0f}) {
        if (s > 0 && kind % 3 == 0) continue;
        const float y = s > 0 ? 1.5f : 1.9f;
        const ObjectId arm = stem({s * 0.55f, y, 0}, {0.34f, 0.62f, 0.34f}, true), tip = stem({s * 0.95f, y + 0.55f, 0}, {0.36f, 1.4f, 0.36f}, false);
        d.join(trunk, arm, grip::Bolted, size * 0.4f);
        d.join(arm, tip, grip::Bolted, size * 0.4f);
    }
}

void addBush(Destruction& d, glm::vec3 at, float size, glm::vec3 leaves) {
    Kit k{d, at};
    for (int i = 0; i < 2; ++i) {
        ObjectDesc o = Kit::desc("Bush", at + glm::vec3(0.45f * f(i) * size, 0.42f * size - 0.10f * f(i), 0.25f * f(i) * size), glm::vec3(1.5f, 1.05f, 1.4f) * size * (1 - 0.3f * f(i)), M::Wood);
        o.shape = ShapeKind::Rock;
        o.fill = 0.012f;
        o.surface = static_cast<int>(Surface::Leaves);
        o.tint = leaves * (1 + 0.25f * f(i));
        k.add(o, true);
    }
}

void addPalm(Destruction& d, glm::vec3 at, float size, int kind) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {0.8f, 0.6f, 0.8f}, 0.02f);
    ObjectId below = kNoObject;
    const float part = 1.35f * size;
    for (int i = 0; i < 4; ++i) {
        ObjectDesc o = Kit::desc("Palm trunk", at + glm::vec3(0, 0.02f + part * (f(i) + 0.5f), 0), {(0.40f - 0.05f * f(i)) * size, part, (0.40f - 0.05f * f(i)) * size}, M::Wood);
        o.shape = ShapeKind::Cylinder;
        o.surface = static_cast<int>(Surface::Bark);
        o.tint = glm::vec3(1.35f, 1.2f, 1.0f) * (1 - 0.06f * f(i % 2));
        const ObjectId id = k.add(o);
        if (below != kNoObject) d.join(below, id, grip::Nailed, 2 * size);
        below = id;
    }
    for (int i = 0; i < 7; ++i) {                            // leaves that hang over all around
        const float turn = 2 * kPi * (f(i) + 0.4f * f(kind % 3)) / 7;
        const glm::quat q = glm::angleAxis(turn, glm::vec3(0, 1, 0)) * glm::angleAxis(0.28f + 0.10f * f(i % 2), glm::vec3(1, 0, 0));
        ObjectDesc o = Kit::desc("Palm leaf", at + glm::vec3(0, 0.02f + 4 * part - 0.02f, 0) + q * glm::vec3(0, 0, 1.15f * size), {0.62f * size, 0.05f, 2.3f * size}, M::Wood);
        o.fill = 0.06f;
        o.surface = static_cast<int>(Surface::Frond);
        o.tint = glm::vec3(0.13f, 0.24f, 0.05f) * (1 + 0.12f * f(i % 3));
        o.at.rot = q;
        d.join(below, k.add(o), grip::Bolted, 2 * size);
    }
}

void addParasol(Destruction& d, glm::vec3 at, glm::vec3 paint) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 0.03f);
    const ObjectId pole = k.bar("Pole", {0, 0.03f + 1.1f, 0}, {0.07f, 2.2f, 0.07f}, {0.85f, 0.83f, 0.78f});
    ObjectDesc o = Kit::desc("Parasol", at + glm::vec3(0, 2.27f, 0), {2.3f, 0.08f, 2.3f}, M::Wood);
    o.shape = ShapeKind::Cylinder;
    o.fill = 0.10f;
    o.surface = static_cast<int>(Surface::Fabric);
    o.tint = paint;
    d.join(pole, k.add(o), grip::Bolted, 1);
}

void addSolarPanel(Destruction& d, glm::vec3 at) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {1.0f, 0.6f, 1.0f}, 0.03f);
    const ObjectId post = k.bar("Post", {0, 0.03f + 0.7f, 0}, {0.18f, 1.4f, 0.18f}, {0.5f, 0.5f, 0.5f});
    ObjectDesc o = Kit::desc("Solar panel", at + glm::vec3(0, 1.62f, 0), {3.8f, 0.08f, 2.2f}, M::Glass);
    o.surface = kPaint;                                      // dark and shiny
    o.tint = {0.015f, 0.03f, 0.09f};
    o.at.rot = glm::angleAxis(0.42f, glm::vec3(1, 0, 0));
    const ObjectId id = d.part(o);
    d.join(post, id, grip::Nailed, 0.5f);
}
} // namespace fr
