#include "game/wild_buildings.h"
#include "game/kit.h"
#include "physics/land.h"
#include <cmath>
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
        k.add(o);
    }
    const float top = tall * f(kRows);
    for (int i = 0; i < kAcross / 2; ++i) k.part("Walkway", {mid(i, kAcross / 2) * 2 * wide, top + 0.15f, 0}, {2 * wide, 0.3f, 4.4f}, M::Concrete);
    for (float z : {-2.1f, 2.1f}) for (int i = 0; i < kAcross / 2; ++i) k.painted("Railing", {mid(i, kAcross / 2) * 2 * wide, top + 0.3f + 0.5f, z}, {2 * wide - 0.1f, 1.0f, 0.06f}, M::Steel, {0.75f, 0.50f, 0.05f}, 0, 0.10f);
    // Two small towers with the machines that lift the gates.
    for (float x : {-9.0f, 9.0f}) {
        for (float s : {-1.0f, 1.0f}) { k.part("Gate tower", {x + s * 1.35f, top + 0.3f + 1.3f, 0}, {0.3f, 2.6f, 3}, M::Concrete); k.part("Gate tower", {x, top + 0.3f + 1.3f, s * 1.35f}, {2.4f, 2.6f, 0.3f}, M::Concrete); }
        k.painted("Tower roof", {x, top + 2.9f + 0.12f, 0}, {3.4f, 0.24f, 3.4f}, M::Concrete, {0.45f, 0.13f, 0.06f});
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
void buildAdobe(Destruction& d, const char* name, glm::vec3 at, int wide, int deep, int storeys, float front, glm::vec3 clay) {
    d.site(name, at);
    Kit k{d, at, front};
    constexpr float bay = 2.4f, H = 2.9f, t = 0.42f;
    const float L = bay * f(wide), D = bay * f(deep);
    k.ground({L + 0.8f, 0.7f, D + 0.8f});
    auto mud = [&](const char* n, glm::vec3 p, glm::vec3 s, M m = M::Brick) { ObjectDesc o = Kit::desc(n, k.place(p), s, m); o.surface = kDirt; o.tint = clay; return k.add(o); };
    float y = kBase;
    for (int s = 0; s < storeys; ++s) {
        for (int i = 0; i < wide; ++i) for (float z : {-1.0f, 1.0f}) {
            const float x = mid(i, wide) * bay, zz = z * (D - t) * 0.5f;
            const bool door = z < 0 && !s && i == wide / 2, window = !door && (i + s) % 2 == (z < 0 ? (wide / 2 + 1) % 2 : 0);
            if (!door && !window) { mud("Clay wall", {x, y + H * 0.5f, zz}, {bay, H, t}); continue; }
            for (float e : {-1.0f, 1.0f}) mud("Clay wall", {x + e * (bay * 0.5f - 0.32f), y + 1.15f, zz}, {0.64f, 2.3f, t});
            k.part("Lintel", {x, y + 2.3f + 0.12f, zz}, {bay, 0.24f, t}, M::Wood);
            mud("Clay wall", {x, y + 2.54f + (H - 2.54f) * 0.5f, zz}, {bay, H - 2.54f, t}, M::Concrete);         // bricks alone cannot span a window
            if (window) { mud("Clay wall", {x, y + 0.45f, zz}, {bay - 1.28f, 0.9f, t}); k.part("Window", {x, y + 0.9f + 0.7f, zz}, {bay - 1.28f, 1.4f, 0.03f}, M::Glass); }
        }
        for (int j = 0; j < deep; ++j) for (float x : {-1.0f, 1.0f}) {
            const float room = (D - 2 * t) / f(deep);
            mud("Clay wall", {x * (L - t) * 0.5f, y + H * 0.5f, mid(j, deep) * room}, {t, H, room});
        }
        y += H;
        const int beams = wide * 2;
        for (int i = 0; i <= beams; ++i) {
            ObjectDesc o = Kit::desc("Roof beam", k.place({(f(i) - f(beams) * 0.5f) * (L - 0.3f) / f(beams), y + 0.13f, -0.35f}), {0.26f, D + 0.7f, 0.26f}, M::Wood);
            o.shape = ShapeKind::Box;
            o.size = {0.24f, 0.26f, D + 0.7f};
            o.tint = {0.62f, 0.44f, 0.30f};
            k.add(o);
        }
        for (int i = 0; i < wide; ++i) for (int j = 0; j < deep; ++j) mud(s + 1 < storeys ? "Clay floor" : "Clay roof", {mid(i, wide) * bay, y + 0.26f + 0.10f, mid(j, deep) * bay}, {bay, 0.20f, bay}, M::Wood);     // earth on boards
        y += 0.46f;
    }
    // A low wall around the roof.
    for (int i = 0; i < wide; ++i) for (float z : {-1.0f, 1.0f}) mud("Parapet", {mid(i, wide) * bay, y + 0.25f + (i % 2 ? 0.0f : 0.10f), z * (D - 0.3f) * 0.5f}, {bay, 0.5f + (i % 2 ? 0.0f : 0.2f), 0.3f});
    for (int j = 0; j < deep; ++j) for (float x : {-1.0f, 1.0f}) mud("Parapet", {x * (L - 0.3f) * 0.5f, y + 0.25f, mid(j, deep) * (D - 0.6f) / f(deep)}, {0.3f, 0.5f, (D - 0.6f) / f(deep)});
}

void buildChalet(Destruction& d, const char* name, glm::vec3 at, float front, glm::vec3 paint, int bays, int storeys) {
    d.site(name, at);
    Kit k{d, at, front};
    constexpr float bay = 2.6f, t = 0.24f, H = 2.7f;
    const float L = bay * f(bays), D = 7.2f, W = D - 2 * t;
    k.ground({L + 0.8f, 0.8f, D + 0.8f});
    const glm::vec3 dark(0.42f, 0.28f, 0.19f), snow(0.80f, 0.84f, 0.90f);
    auto log = [&](const char* n, glm::vec3 p, glm::vec3 s, glm::vec3 c) { ObjectDesc o = Kit::desc(n, k.place(p), s, M::Wood); o.tint = c; return k.add(o); };
    float y = kBase;
    for (int s = 0; s < storeys; ++s) {
        const M m = s ? M::Wood : M::Stone;
        const float th = s ? t : 0.36f;
        auto wall = [&](glm::vec3 p, glm::vec3 z) { if (m == M::Wood) log("Log wall", p, z, paint); else k.part("Stone wall", p, z, m); };
        for (int i = 0; i < bays; ++i) for (float z : {-1.0f, 1.0f}) {
            const float x = mid(i, bays) * bay, zz = z * (D - th) * 0.5f;
            const bool door = z < 0 && !s && i == bays / 2;
            for (float e : {-1.0f, 1.0f}) wall({x + e * (bay * 0.5f - 0.35f), y + 1.05f, zz}, {0.7f, 2.1f, th});
            wall({x, y + 2.1f + 0.3f, zz}, {bay, 0.6f, th});
            if (door) continue;
            wall({x, y + 0.4f, zz}, {bay - 1.4f, 0.8f, th});
            k.part("Window", {x, y + 0.8f + 0.65f, zz}, {bay - 1.4f, 1.3f, 0.03f}, M::Glass);
        }
        const float room = (D - 2 * th) / 3;
        for (int j = 0; j < 3; ++j) for (float x : {-1.0f, 1.0f}) wall({x * (L - th) * 0.5f, y + H * 0.5f, mid(j, 3) * room}, {th, H, room});
        y += H;
        for (int i = 0; i <= bays * 2; ++i) log("Floor beam", {(f(i) - f(bays)) * (L - 0.22f) / f(bays * 2), y + 0.12f, 0}, {0.18f, 0.24f, D}, dark);
        for (int i = 0; i < bays; ++i) for (int j = 0; j < 3; ++j) log("Floor boards", {mid(i, bays) * bay, y + 0.24f + 0.04f, mid(j, 3) * D / 3}, {bay, 0.08f, D / 3}, {0.95f, 0.85f, 0.7f});
        y += 0.32f;
        // A balcony above the door.
        if (!s && storeys > 1) {
            for (float x : {-bay * 0.75f, bay * 0.75f}) log("Balcony beam", {x, y - 0.20f, -D * 0.5f - 0.5f}, {0.16f, 0.24f, 1.0f}, dark);
            log("Balcony", {0, y - 0.04f, -D * 0.5f - 0.5f}, {bay * 1.7f, 0.08f, 1.0f}, dark);
            log("Balcony rail", {0, y + 0.45f, -D * 0.5f - 0.94f}, {bay * 1.7f, 0.9f, 0.08f}, paint * 1.2f);
        }
    }
    // The roof: walls that narrow in steps carry beams, and the boards on them make a steep slope with snow on it.
    constexpr int steps = 4;
    const float rise = 0.85f;
    std::vector<ObjectId> purlins[steps][2];
    for (int s = 0; s < steps; ++s) {
        const float half = D * 0.5f * (1 - f(s) / steps), yy = y + rise * f(s);
        for (float x : {-1.0f, 1.0f}) log("Gable", {x * (L - t) * 0.5f, yy + rise * 0.5f, 0}, {t, rise, 2 * half - D / steps * 0.9f}, paint);
        if (bays > 3) log("Truss", {0, yy + rise * 0.5f, 0}, {t, rise, 2 * half - D / steps * 0.9f}, dark);
        for (float z : {-1.0f, 1.0f}) {
            for (int i = 0; i < (bays > 3 ? 2 : 1); ++i) {
                const float n = bays > 3 ? 2.0f : 1.0f;
                const float zz = z * (half - D / steps * 0.45f + 0.09f);
                purlins[s][z > 0].push_back(log("Purlin", {(f(i) - (n - 1) * 0.5f) * L / n, yy + rise - 0.13f, zz}, {L / n + (n > 1 ? 0.45f : 0.9f), 0.26f, 0.18f}, dark));
            }
        }
    }
    const float slope = std::atan2(rise, D / 2 / steps), run = std::hypot(rise, D / 2 / steps);
    for (int s = 0; s < steps; ++s) for (float z : {-1.0f, 1.0f}) for (int i = 0; i < bays; ++i) {
        const float half = D * 0.5f * (1 - (f(s) + 0.5f) / steps);
        ObjectDesc o = Kit::desc("Roof", k.place({mid(i, bays) * (L + 1.0f) / f(bays), y + rise * (f(s) + 0.5f) + 0.36f, z * (half + 0.10f)}), {(L + 1.0f) / f(bays), 0.10f, run}, M::Wood);
        o.at.rot = glm::angleAxis(z * front * slope, glm::vec3(1, 0, 0));
        o.surface = static_cast<int>(Surface::Fabric);
        o.tint = snow;
        o.fill = 0.8f;
        const ObjectId id = d.part(o);                       // it lies askew, so it has to be told what holds it
        for (ObjectId p : purlins[s][z > 0]) d.join(p, id, grip::Nailed, 0.62f);
    }
    const float up = rise * steps + 1.3f;
    k.painted("Chimney", {L * 0.25f, y + up * 0.5f, D * 0.10f}, {0.7f, up, 0.7f}, M::Brick, {0.45f, 0.20f, 0.13f}, 0, 0.25f);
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

ObjectId buildLiftMast(Destruction& d, glm::vec3 at, float tall) {
    Kit k{d, at};
    const glm::vec3 paint(0.10f, 0.24f, 0.40f);
    k.add(Kit::desc("Foundation", at + glm::vec3(0, -0.6f, 0), {2.2f, 2.4f, 2.2f}, M::Concrete), true);
    const int n = 3;
    for (int i = 0; i < n; ++i) {
        ObjectDesc o = Kit::desc("Lift mast", at + glm::vec3(0, 0.6f + (f(i) + 0.5f) * tall / n, 0), {0.7f - 0.08f * f(i), tall / n, 0.7f - 0.08f * f(i)}, M::Steel);
        o.shape = ShapeKind::Cylinder;
        o.fill = 0.2f;
        o.surface = kPaint;
        o.tint = paint;
        k.add(o);
    }
    return k.painted("Lift arm", {0, 0.6f + tall + 0.15f, 0}, {0.5f, 0.3f, 5.2f}, M::Steel, paint, 0, 0.15f);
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

void addSnowman(Destruction& d, glm::vec3 at) {
    Kit k{d, at};
    const float size[] = {1.1f, 0.8f, 0.55f};
    float y = 0.0f;
    ObjectId below = k.footing({0, 0, 0}, {0.9f, 0.4f, 0.9f}, 0.02f);
    for (float s : size) {
        ObjectDesc o = Kit::desc("Snowman", at + glm::vec3(0, y + s * 0.46f, 0), glm::vec3(s), M::Plastic);
        o.shape = ShapeKind::Sphere;
        o.surface = static_cast<int>(Surface::Fabric);
        o.tint = {0.84f, 0.88f, 0.94f};
        o.fill = 0.3f;
        const ObjectId id = k.add(o);
        d.join(below, id, grip::Bolted, 0.3f);
        below = id;
        y += s * 0.84f;
    }
    const ObjectId hat = k.painted("Hat", {0, y + 0.17f, 0}, {0.34f, 0.30f, 0.34f}, M::Wood, {0.03f, 0.03f, 0.04f});
    d.join(below, hat, grip::Nailed, 0.4f);
}
} // namespace fr
