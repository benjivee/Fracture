#include "game/region_buildings.h"
#include "game/kit.h"
#include "game/shapes.h"
#include <string_view>
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kBase = 0.15f;
const glm::vec3 kWhite(0.82f, 0.82f, 0.79f), kDark(0.07f, 0.08f, 0.09f), kRed(0.58f, 0.06f, 0.04f);
float f(int i) { return static_cast<float>(i); }
float mid(int i, int n) { return f(i) - f(n - 1) * 0.5f; }   // the middles of n things in a row, around 0
}

// ---------------------------------------------------------------- Harbor Bay

// Plates on ribs. The keel lies on blocks at the bottom of the sea, until the ship is let go.
Freighter buildFreighter(Destruction& d, glm::vec3 at, float floor) {
    Freighter out;
    out.site = d.site("Freighter", at);
    Kit k{d, at};
    constexpr int n = 9;
    constexpr float seg = 6, keel = -4.2f, water = 0, deck = 3.4f, plate = 0.14f;
    const glm::vec3 below(0.42f, 0.07f, 0.05f), above(0.06f, 0.10f, 0.16f);
    auto width = [&](int i) { return i == n - 1 ? 4.0f : i == n - 2 ? 8.0f : 11.0f; };
    auto steel = [&](const char* name, glm::vec3 p, glm::vec3 s, glm::vec3 paint, float fill) { return k.painted(name, p, s, M::Steel, paint, 0, fill); };
    for (int i = 0; i < n; i += 2) {                         // the blocks
        const float h = at.y + keel - floor;
        ObjectDesc o = Kit::desc("Keel block", {at.x + mid(i, n) * seg, floor + h * 0.5f, at.z}, {1.6f, h, 3.2f}, M::Concrete);
        k.add(o, true);
    }
    for (int i = 0; i < n; ++i) steel("Keel", {mid(i, n) * seg, keel + 0.2f, 0}, {seg, 0.4f, width(i)}, below, 0.22f);
    for (int i = 0; i < n; ++i) {
        const float x = mid(i, n) * seg, w = width(i), low = keel + 0.4f;
        // Two ribs under each piece of deck, one of them a wall right across.
        steel("Bulkhead", {x - seg * 0.5f + 0.1f, (low + deck) * 0.5f, 0}, {0.2f, deck - low, w - 2 * plate}, above, 0.16f);
        if (i < 2) steel("Bulkhead", {x + 0.2f, (low + deck) * 0.5f, 0}, {0.2f, deck - low, w - 2 * plate}, above, 0.16f);      // the cabins stand on these
        else steel("Rib", {x + 0.2f, deck - 0.2f, 0}, {0.24f, 0.4f, w - 2 * plate}, above, 0.4f);
        for (float s : {-1.0f, 1.0f}) {
            for (int q = 0; q < 4; ++q) {
                const float lo = q < 2 ? low : water + 0.4f, hi = q < 2 ? water + 0.4f : deck;
                ObjectDesc o = Kit::desc("Hull plate", at + glm::vec3(x + (f(q % 2) - 0.5f) * seg * 0.5f, (lo + hi) * 0.5f, s * (w - plate) * 0.5f), {seg * 0.5f, hi - lo, plate}, M::Steel);
                o.surface = static_cast<int>(Surface::PaintedSmooth);
                o.tint = q < 2 ? below : above;
                o.fill = 0.14f;
                o.sheet = true;
                const ObjectId id = k.add(o);
                if (q < 2) out.hull.push_back(id);
            }
        }
        for (float z : {-0.25f, 0.25f}) steel("Deck", {x, deck + 0.06f, z * w}, {seg, 0.12f, w * 0.5f}, {0.30f, 0.16f, 0.12f}, 0.6f);
        for (float s : {-1.0f, 1.0f}) if (s > 0 || i != 3) steel("Railing", {x, deck + 0.12f + 0.45f, s * (w * 0.5f - 0.05f)}, {seg - 0.1f, 0.9f, 0.05f}, kWhite, 0.12f);
    }
    steel("Bow", {f(n) * seg * 0.5f - 0.07f, (keel + 0.4f + deck) * 0.5f, 0}, {0.14f, deck - keel - 0.4f, 4.0f - 2 * plate}, above, 0.14f);
    // The superstructure stands at the stern: three floors and a bridge.
    const float top = deck + 0.12f, x0 = -f(n) * seg * 0.5f;
    for (int s = 0; s < 3; ++s) {
        const float y = top + 2.7f * f(s), L = 8.0f - f(s), W = 9.0f - f(s) * 1.2f, x = x0 + 5;
        for (float z : {-1.0f, 1.0f}) for (int q = 0; q < 2; ++q) {
            const float cx = x + (f(q) - 0.5f) * L * 0.5f;
            steel("Cabin wall", {cx, y + 0.6f, z * W * 0.5f}, {L * 0.5f, 1.2f, 0.10f}, kWhite, 0.4f);
            for (float e : {-1.0f, 1.0f}) steel("Cabin post", {cx + e * (L * 0.25f - 0.15f), y + 1.65f, z * W * 0.5f}, {0.30f, 0.9f, 0.10f}, kWhite, 0.5f);
            k.part("Window", {cx, y + 1.65f, z * W * 0.5f}, {L * 0.5f - 0.6f, 0.9f, 0.03f}, M::Glass);
            steel("Cabin wall", {cx, y + 2.34f, z * W * 0.5f}, {L * 0.5f, 0.48f, 0.10f}, kWhite, 0.4f);
        }
        for (float e : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) steel("Cabin wall", {x + e * (L * 0.5f - 0.05f), y + 1.29f, z * (W * 0.25f + 0.4f)}, {0.10f, 2.58f, W * 0.5f - 0.9f}, kWhite, 0.4f);
        for (float z : {-0.25f, 0.25f}) steel("Cabin deck", {x, y + 2.64f, z * (W + 0.6f)}, {L + 0.8f, 0.12f, (W + 0.6f) * 0.5f}, {0.45f, 0.47f, 0.48f}, 0.35f);
    }
    const float roof = top + 8.1f;
    ObjectDesc funnel = Kit::desc("Funnel", at + glm::vec3(x0 + 3.8f, roof + 1.5f, 0), {2.0f, 3.0f, 2.0f}, M::Steel);
    funnel.shape = ShapeKind::Cylinder;
    funnel.surface = static_cast<int>(Surface::PaintedSmooth);
    funnel.tint = kRed;
    funnel.fill = 0.05f;
    k.add(funnel);
    steel("Mast", {x0 + 6.5f, roof + 2.2f, 0}, {0.16f, 4.4f, 0.16f}, kWhite, 0.5f);
    return out;
}

void buildQuayCrane(Destruction& d, const char* name, glm::vec3 at) {
    d.site(name, at);
    Kit k{d, at};
    const glm::vec3 paint(0.08f, 0.26f, 0.44f), stripe(0.75f, 0.18f, 0.05f);
    constexpr float X = 5, Z = 5, leg = 0.7f, tier = 7;
    auto steel = [&](const char* n, glm::vec3 p, glm::vec3 s, float fill, glm::vec3 c) { return k.painted(n, p, s, M::Steel, c, 0, fill); };
    for (float x : {-X, X}) for (float z : {-Z, Z}) k.footing({x, 0, z}, {2.2f, 0.9f, 2.2f}, kBase);
    for (int t = 0; t < 3; ++t) {
        const float y = kBase + tier * f(t);
        for (float x : {-X, X}) for (float z : {-Z, Z}) steel("Crane leg", {x, y + tier * 0.5f, z}, {leg, tier, leg}, 0.16f, paint);
        if (t) for (float x : {-X, X}) steel("Crane beam", {x, y + tier - 0.35f, 0}, {0.5f, 0.7f, 2 * Z - leg}, 0.16f, paint);   // the lowest one is left out: lorries pass there
        for (float z : {-Z, Z}) steel("Crane beam", {0, y + tier - 0.35f, z}, {2 * X - leg, 0.7f, 0.5f}, 0.16f, paint);
    }
    const float top = kBase + 3 * tier;
    // The arm is two girders side by side, with the machine house on its short end.
    for (float x : {-1.6f, 1.6f}) {
        steel("Crane arm", {x, top + 0.7f, 0}, {0.7f, 1.4f, 2 * Z + 1}, 0.06f, stripe);
        for (int i = 0; i < 4; ++i) steel("Crane arm", {x, top + 0.7f, Z + 0.5f + 2.3f + 4.6f * f(i)}, {0.7f, 1.4f - 0.20f * f(i), 4.6f}, 0.02f, stripe);
        for (int i = 0; i < 2; ++i) steel("Crane arm", {x, top + 0.7f, -Z - 0.5f - 2 - 4 * f(i)}, {0.7f, 1.4f, 4}, 0.06f, stripe);
    }
    for (int i = 0; i < 5; ++i) steel("Crane tie", {0, top + 0.7f, Z + 0.7f + 4.5f * f(i)}, {2.5f, 0.3f, 0.3f}, 0.05f, stripe);
    steel("Machine house", {0, top + 1.4f + 1.3f, -Z - 3.2f}, {4.6f, 2.6f, 5}, 0.015f, kWhite);
    k.part("Counterweight", {0, top + 0.7f, -Z - 3.0f}, {2.5f, 1.0f, 0.9f}, M::Concrete);
    steel("Crane cab", {0, top - 0.9f + 0.7f, Z + 2.2f}, {2.5f, 1.0f, 1.6f}, 0.02f, kWhite);
}

void buildLighthouse(Destruction& d, glm::vec3 at) {
    d.site("Lighthouse", at);
    Kit k{d, at};
    constexpr float t = 0.32f, h = 1.5f;
    constexpr int rings = 11;
    k.ground({5.6f, 0.9f, 5.6f});
    float y = kBase;
    for (int r = 0; r < rings; ++r, y += h) {                // four panels go round like a pinwheel, every other ring the other way
        const float wide = 4.0f - 0.10f * f(r), side = wide - t, off = side * 0.5f, s = r % 2 ? -t * 0.5f : t * 0.5f;
        const glm::vec3 paint = r / 2 % 2 ? kRed : kWhite;
        k.painted("Lighthouse wall", {s, y + h * 0.5f, off}, {side, h, t}, M::Concrete, paint);
        if (r) k.painted("Lighthouse wall", {-s, y + h * 0.5f, -off}, {side, h, t}, M::Concrete, paint);    // the way in
        k.painted("Lighthouse wall", {off, y + h * 0.5f, -s}, {t, h, side}, M::Concrete, paint);
        k.painted("Lighthouse wall", {-off, y + h * 0.5f, s}, {t, h, side}, M::Concrete, paint);
    }
    k.part("Gallery", {0, y + 0.12f, 0}, {4.4f, 0.24f, 4.4f}, M::Concrete);
    y += 0.24f;
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.painted("Lantern post", {x, y + 0.9f, z}, {0.12f, 1.8f, 0.12f}, M::Steel, kDark);
    for (float e : {-1.0f, 1.0f}) { k.part("Window", {0, y + 0.9f, e}, {1.88f, 1.8f, 0.04f}, M::Glass); k.part("Window", {e, y + 0.9f, 0}, {0.04f, 1.8f, 1.88f}, M::Glass); }
    k.painted("Lamp", {0, y + 0.7f, 0}, {0.8f, 1.4f, 0.8f}, M::Plastic, {1.0f, 0.90f, 0.65f}, 6, 0.3f);
    k.course("Lantern roof", {0, y + 1.9f, 0}, {2.6f, 0.2f, 2.6f}, {1.6f, 1.6f}, M::Steel, kRed, 0.3f);
    for (float e : {-1.0f, 1.0f}) { k.sheet("Railing", {0, y + 0.5f, e * 2.15f}, {4.3f, 1.0f, 0.05f}, kDark); k.sheet("Railing", {e * 2.15f, y + 0.5f, 0}, {0.05f, 1.0f, 4.2f}, kDark); }
}

void buildFuelTank(Destruction& d, glm::vec3 at) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {7, 0.6f, 7}, kBase);
    ObjectDesc o = Kit::desc("Fuel tank", at + glm::vec3(0, kBase + 2.6f, 0), {6.4f, 5.2f, 6.4f}, M::Steel);
    o.shape = ShapeKind::Cylinder;
    o.fill = 0.04f;
    o.blast = 14;
    o.surface = static_cast<int>(Surface::PaintedSmooth);
    o.tint = kWhite;
    k.add(o);
    k.painted("Red stripe", {0, kBase + 5.2f + 0.1f, 0}, {3.0f, 0.2f, 3.0f}, M::Steel, kRed, 0, 0.3f);
}

void buildPier(Destruction& d, glm::vec3 at, float length, float floor) {
    d.site("Fishing pier", at + glm::vec3(0, 0, length * 0.5f));
    Kit k{d, at};
    constexpr float bay = 4, wide = 3.4f, post = 0.32f;
    const int n = static_cast<int>(length / bay);
    const float under = -0.36f;                              // of the beams that lie on the posts
    for (int i = 0; i <= n; ++i) {
        const float z = std::min(f(i) * bay + 0.3f, length - 0.2f);
        for (float x : {-1.0f, 1.0f}) {
            ObjectDesc p = Kit::desc("Pile", at + glm::vec3(x * 1.4f, (floor - at.y + under) * 0.5f - 0.1f, z), {post, under - (floor - at.y) + 0.2f, post}, M::Wood);
            p.tint = {0.55f, 0.50f, 0.45f};
            k.add(p, true);
        }
        k.part("Beam", {0, under + 0.13f, z}, {wide, 0.26f, 0.28f}, M::Wood);
    }
    for (int i = 0; i < n * 2; ++i) k.part("Boards", {0, -0.05f, 0.15f + (f(i) + 0.5f) * bay * 0.5f}, {wide, 0.10f, bay * 0.5f - 0.02f}, M::Wood);
}

// ---------------------------------------------------------------- Green Valley

ObjectId buildWindmill(Destruction& d, glm::vec3 at) {
    d.site("Windmill", at);
    Kit k{d, at, 1, {1.15f, 1.05f, 0.95f}};
    constexpr float t = 0.28f, h = 1.3f;
    constexpr int rings = 7;
    k.ground({6, 0.6f, 6});
    float y = kBase;
    for (int r = 0; r < rings; ++r, y += h) {
        const float wide = 4.6f - 0.22f * f(r), side = wide - t, off = side * 0.5f, s = r % 2 ? -t * 0.5f : t * 0.5f;
        for (float half : {-0.25f, 0.25f}) {
            // The outer faces lean in, so that one ring runs on into the next. At a corner the end of a wall leans as well.
            auto wall = [&](glm::vec3 p, glm::vec3 size) {
                ObjectDesc o = Kit::desc("Brickwork", at + p, size, M::Brick);
                o.tint = k.brick;
                const float edge = wide * 0.5f - 0.01f, in = 0.11f;
                o.word = Kit::slant(p.x - size.x * 0.5f < -edge ? in / size.x : 0, p.x + size.x * 0.5f > edge ? in / size.x : 0, p.z - size.z * 0.5f < -edge ? in / size.z : 0, p.z + size.z * 0.5f > edge ? in / size.z : 0);
                k.add(o);
            };
            wall({s + half * side, y + h * 0.5f, off}, {side * 0.5f, h, t});
            if (r || half > 0) wall({-s + half * side, y + h * 0.5f, -off}, {side * 0.5f, h, t});
            wall({off, y + h * 0.5f, -s + half * side}, {t, h, side * 0.5f});
            wall({-off, y + h * 0.5f, s + half * side}, {t, h, side * 0.5f});
        }
    }
    for (float x : {-1.1f, 0.0f, 1.1f}) k.part("Beam", {x, y + 0.12f, 0}, {0.24f, 0.24f, 3.6f}, M::Wood);
    k.course("Mill cap", {0, y + 0.24f + 0.9f, 0}, {3.2f, 1.8f, 3.4f}, {2.0f, 3.0f}, M::Wood, {0.30f, 0.17f, 0.10f}, 0.12f);
    k.course("Mill cap", {0, y + 0.24f + 2.1f, 0}, {2.0f, 0.6f, 3.0f}, {0.3f, 2.6f}, M::Wood, {0.24f, 0.13f, 0.08f}, 0.2f);
    return k.painted("Mill axle", {0, y + 0.24f + 1.1f, -2.1f}, {0.5f, 0.5f, 0.8f}, M::Wood, {0.35f, 0.28f, 0.22f});
}

void buildSilo(Destruction& d, const char* name, glm::vec3 at) {
    d.site(name, at);
    Kit k{d, at};
    k.ground({4.4f, 0.5f, 4.4f});
    for (int i = 0; i < 5; ++i) {
        ObjectDesc o = Kit::desc("Silo ring", at + glm::vec3(0, kBase + 1.0f + 2.0f * f(i), 0), {3.6f, 2.0f, 3.6f}, M::Steel);
        o.shape = ShapeKind::Cylinder;
        o.fill = 0.05f;
        o.surface = static_cast<int>(Surface::PaintedMetal);
        o.tint = i % 2 ? glm::vec3(0.62f, 0.65f, 0.66f) : glm::vec3(0.52f, 0.55f, 0.57f);
        k.add(o);
    }
    ObjectDesc cap = Kit::desc("Silo cap", at + glm::vec3(0, kBase + 10.3f, 0), {2.6f, 0.6f, 2.6f}, M::Steel);
    cap.shape = ShapeKind::Cylinder;
    cap.fill = 0.08f;
    cap.surface = static_cast<int>(Surface::PaintedSmooth);
    cap.tint = kRed;
    k.add(cap);
}

void buildGreenhouse(Destruction& d, const char* name, glm::vec3 at) {
    d.site(name, at);
    Kit k{d, at};
    constexpr int n = 6;
    constexpr float bay = 2.5f, D = 6, tall = 2.6f, post = 0.10f;
    const glm::vec3 paint(0.78f, 0.80f, 0.78f);
    k.ground({f(n) * bay + 0.6f, 0.4f, D + 0.6f});
    auto X = [&](int i) { return (f(i) - f(n) * 0.5f) * bay; };
    for (int i = 0; i <= n; ++i) for (float z : {-D * 0.5f, 0.0f, D * 0.5f}) k.painted("Greenhouse post", {X(i), kBase + tall * 0.5f, z}, {post, tall, post}, M::Steel, paint, 0, 0.5f);
    for (int i = 0; i <= n; ++i) k.painted("Greenhouse beam", {X(i), kBase + tall + 0.06f, 0}, {post, 0.12f, D + post}, M::Steel, paint, 0, 0.5f);
    for (int i = 0; i < n; ++i) {
        const float x = X(i) + bay * 0.5f;
        for (float z : {-1.0f, 1.0f}) {
            if (!(z < 0 && i == n / 2)) k.part("Window", {x, kBase + tall * 0.5f, z * D * 0.5f}, {bay - post, tall, 0.03f}, M::Glass);
            for (float q : {0.25f, 0.75f}) k.part("Window", {x, kBase + tall + 0.135f, z * D * 0.5f * q}, {bay, 0.03f, D * 0.25f}, M::Glass);
        }
    }
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.part("Window", {x * f(n) * bay * 0.5f, kBase + tall * 0.5f, z * D * 0.25f}, {0.03f, tall, D * 0.5f - post}, M::Glass);
    // Beds with something green in them.
    for (float z : {-1.6f, 1.6f}) for (int i = 0; i < 4; ++i) {
        k.painted("Plant bed", {mid(i, 4) * 3.2f, kBase + 0.25f, z}, {2.8f, 0.5f, 1.2f}, M::Wood, {0.32f, 0.22f, 0.14f}, 0, 0.5f);
        ObjectDesc o = Kit::desc("Plants", at + glm::vec3(mid(i, 4) * 3.2f, kBase + 0.72f, z), {2.4f, 0.44f, 0.9f}, M::Wood);
        o.fill = 0.02f;
        o.surface = static_cast<int>(Surface::Fabric);
        o.tint = i % 2 ? glm::vec3(0.12f, 0.26f, 0.05f) : glm::vec3(0.24f, 0.30f, 0.06f);
        k.add(o);
    }
}

void buildChurch(Destruction& d, glm::vec3 at, ObjectId& bell, const char* name) {
    d.site(name, at);
    Kit k{d, at};
    const bool chapel = std::string_view(name) == "Cinder chapel";      // a short nave and a stout tower with a flat hat
    constexpr float D = 7.2f, t = 0.36f, h = 1.1f, w = 1.5f;
    constexpr int rows = 4;
    const int n = chapel ? 6 : 8;
    const float L = w * f(n), x0 = 3.8f - L * 0.5f;
    k.footing({x0, 0, 0}, {L + 0.8f, 0.6f, D + 0.8f}, kBase);
    k.footing({6.2f, 0, 0}, {4.4f, 0.8f, 4.4f}, kBase);
    for (int r = 0; r < rows; ++r) {
        const float y = kBase + (f(r) + 0.5f) * h;
        for (float z : {-1.0f, 1.0f}) for (int i = 0; i < n; ++i) {
            const float x = x0 + mid(i, n) * w;
            const bool door = z < 0 && i == 1 && r < 2, window = (r == 1 || r == 2) && i % 2 == 0;
            if (door) continue;
            k.part(window ? "Window" : "Stone wall", {x, y, z * (D - t) * 0.5f}, {w, h, window ? 0.04f : t}, window ? M::Glass : M::Stone);
        }
        for (float e : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i) k.part("Stone wall", {x0 + e * (L - t) * 0.5f, y, mid(i, 4) * (D - 2 * t) * 0.25f}, {t, h, (D - 2 * t) * 0.25f}, M::Stone);
    }
    const float top = kBase + f(rows) * h;
    for (int i = 0; i <= n; ++i) {                           // a timber roof in courses
        const float x = x0 + (f(i) - f(n) * 0.5f) * (w - 0.04f);
        k.part("Rafter", {x, top + 0.15f, 0}, {0.16f, 0.30f, D}, M::Wood);
    }
    for (int s = 0; s < 3; ++s) for (int i = 0; i < 4; ++i)
        k.course("Roof", {x0 + mid(i, 4) * L * 0.25f, top + 0.30f + 0.30f + 0.6f * f(s), 0}, {L * 0.25f, 0.6f, D + 0.4f - 2.2f * f(s)}, {L * 0.25f, s < 2 ? D - 1.8f - 2.2f * f(s) : 0.1f}, M::Wood, {0.20f, 0.10f, 0.07f}, 0.12f);
    // The tower, with the bell under its spire.
    constexpr float tw = 3.4f, th = 1.4f;
    float y = kBase;
    const int storeys = chapel ? 6 : 8;
    for (int r = 0; r < storeys; ++r, y += th) {
        const float side = tw - t, off = side * 0.5f, s = r % 2 ? -t * 0.5f : t * 0.5f;
        if (r == storeys - 1) {                                        // open on all sides
            for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.part("Stone post", {6.2f + x * off, y + th * 0.5f, z * off}, {0.5f, th, 0.5f}, M::Stone);
            continue;
        }
        k.part("Stone wall", {6.2f + s, y + th * 0.5f, off}, {side, th, t}, M::Stone);
        k.part("Stone wall", {6.2f - s, y + th * 0.5f, -off}, {side, th, t}, M::Stone);
        k.part("Stone wall", {6.2f + off, y + th * 0.5f, -s}, {t, th, side}, M::Stone);
        k.part("Stone wall", {6.2f - off, y + th * 0.5f, s}, {t, th, side}, M::Stone);
    }
    for (float z : {-1.0f, 0.0f, 1.0f}) k.part("Beam", {6.2f, y + 0.13f, z * 1.5f}, {tw + 0.2f, 0.26f, 0.26f}, M::Wood);
    ObjectDesc b = Kit::desc("Church bell", at + glm::vec3(6.2f, y - 0.5f, 0), {0.9f, 1.0f, 0.9f}, M::Steel);
    b.shape = ShapeKind::Cylinder;
    b.fill = 0.25f;
    b.surface = static_cast<int>(Surface::PaintedSmooth);
    b.tint = {0.70f, 0.48f, 0.14f};
    bell = k.add(b);
    const bool city = std::string_view(name) == "City church";
    if (city) {                                              // an onion of copper, a round choir behind and two small towers
        const glm::vec3 copper(0.24f, 0.44f, 0.36f), foot(6.2f, y + 0.26f, 0);
        const float r[] = {1.45f, 1.85f, 1.80f, 1.25f, 0.55f, 0.04f}, h[] = {0.6f, 0.6f, 0.8f, 0.9f, 1.6f};
        for (float up = 0; const int q : {0, 1, 2, 3, 4}) { k.drum("Onion", foot + glm::vec3(0, up, 0), r[q], r[q + 1], h[q], M::Steel, copper * (q % 2 ? 0.94f : 1.0f), 0.01f); up += h[q]; }
        for (float z : {-1.0f, 1.0f}) {
            const glm::vec3 c(x0 - L * 0.5f + 0.2f, 0, z * (D * 0.5f + 0.9f));
            k.footing(c, {2.2f, 0.7f, 2.2f}, kBase);
            for (int i = 0; i < 4; ++i) k.drum("Round tower", c + glm::vec3(0, kBase + 1.6f * f(i), 0), 0.85f, 0.85f, 1.6f, M::Stone, glm::vec3(0.62f, 0.58f, 0.50f) * (i % 2 ? 0.95f : 1.0f), 0.4f);
            addCone(k, c + glm::vec3(0, kBase + 6.4f, 0), 1.05f, 2.4f, copper, 2);
        }
    } else if (chapel) for (int s = 0; s < 2; ++s) k.course("Spire", {6.2f, y + 0.26f + 0.35f + 0.7f * f(s), 0}, {4.4f - 2.1f * f(s), 0.7f, 4.4f - 2.1f * f(s)}, glm::vec2(s ? 0.1f : 2.3f), M::Wood, {0.30f, 0.13f, 0.09f}, 0.10f);
    else for (int s = 0; s < 5; ++s) k.course("Spire", {6.2f, y + 0.26f + 0.6f + 1.2f * f(s), 0}, {3.6f - 0.7f * f(s), 1.2f, 3.6f - 0.7f * f(s)}, glm::vec2(s < 4 ? 2.9f - 0.7f * f(s) : 0.1f), M::Wood, {0.16f, 0.19f, 0.22f}, 0.10f);
}

void buildCabin(Destruction& d, glm::vec3 at) {
    d.site("Forest cabin", at);
    Kit k{d, at};
    constexpr float L = 6, D = 5, t = 0.24f, log = 0.42f;
    k.ground({L + 0.6f, 0.5f, D + 0.6f});
    const glm::vec3 bark(0.62f, 0.44f, 0.30f);
    auto wood = [&](glm::vec3 p, glm::vec3 s) { ObjectDesc o = Kit::desc("Log", at + p, s, M::Wood); o.tint = bark; k.add(o); };
    for (int r = 0; r < 6; ++r) {
        const float y = kBase + (f(r) + 0.5f) * log;
        for (float z : {-1.0f, 1.0f}) {
            const bool gap = z < 0 && r < 5;                 // the door
            for (float x : {-1.0f, 1.0f}) wood({x * (gap ? 1.75f : 1.5f), y, z * (D - t) * 0.5f}, {gap ? 2.5f : 3.0f, log, t});
        }
        for (float x : {-1.0f, 1.0f}) wood({x * (L - t) * 0.5f, y, 0}, {t, log, D - 2 * t});
    }
    const float top = kBase + 6 * log;
    for (int i = 0; i < 5; ++i) k.part("Rafter", {mid(i, 5) * 1.45f, top + 0.12f, 0}, {0.16f, 0.24f, D + 0.6f}, M::Wood);
    for (int s = 0; s < 3; ++s) for (float x : {-1.0f, 1.0f}) k.course("Roof", {x * 1.65f, top + 0.24f + 0.25f + 0.5f * f(s), 0}, {3.3f, 0.5f, D + 0.8f - 1.7f * f(s)}, {3.3f, s < 2 ? D - 0.9f - 1.7f * f(s) : 0.4f}, M::Wood, {0.13f, 0.20f, 0.11f}, 0.12f);
    // A porch on tree trunks, and a chimney of stones beside the house.
    const float zp = -D * 0.5f - 1.7f;
    k.footing({0, 0, zp}, {L, 0.5f, 0.5f}, kBase);
    for (float x : {-2.7f, -0.9f, 0.9f, 2.7f}) k.drum("Trunk", {x, kBase, zp}, 0.13f, 0.11f, 2.1f, M::Wood, bark * 0.5f);
    k.part("Beam", {0, kBase + 2.2f, zp}, {L, 0.2f, 0.2f}, M::Wood);
    for (int i = 0; i < 3; ++i) k.part("Porch roof", {mid(i, 3) * 2, kBase + 2.35f, zp + 0.75f}, {2, 0.1f, 1.88f}, M::Wood);
    k.footing({L * 0.5f + 0.62f, 0, 0.6f}, {1.3f, 0.6f, 1.6f}, kBase);
    for (int i = 0; i < 6; ++i) k.part("Chimney stone", {L * 0.5f + 0.62f, kBase + 0.8f * (f(i) + 0.5f), 0.6f}, {1.1f - 0.1f * f(i), 0.8f, 1.4f - 0.14f * f(i)}, M::Stone);
}

void buildTimberBridge(Destruction& d, glm::vec3 at, float span, float floor) {
    d.site("Timber bridge", at);
    Kit k{d, at};
    const int n = static_cast<int>(span / 3);
    const float bay = span / f(n);
    for (int i = 0; i <= n; ++i) {
        const float z = (f(i) - f(n) * 0.5f) * bay;
        for (float x : {-2.6f, 0.0f, 2.6f}) k.add(Kit::desc("Pile", at + glm::vec3(x, (floor - 0.64f) * 0.5f, z), {0.4f, -0.64f - floor, 0.4f}, M::Wood), true);
        k.part("Beam", {0, -0.64f + 0.2f, z}, {6.4f, 0.4f, 0.4f}, M::Wood);
    }
    for (int i = 0; i < n; ++i) for (int q = 0; q < 2; ++q) {
        const float z = (f(i) - f(n) * 0.5f + 0.25f + 0.5f * f(q)) * bay;
        for (float x : {-1.0f, 1.0f}) k.part("Boards", {x * 1.65f, -0.24f + 0.12f, z}, {3.3f, 0.24f, bay * 0.5f}, M::Wood);
        for (float x : {-1.0f, 1.0f}) if (!q) { k.part("Post", {x * 3.15f, 0.5f, z}, {0.16f, 1.0f, 0.16f}, M::Wood); }
    }
    for (float x : {-1.0f, 1.0f}) for (int i = 0; i + 1 < n; ++i) k.part("Rail", {x * 3.15f, 1.07f, (f(i) - f(n) * 0.5f + 0.75f) * bay}, {0.16f, 0.14f, bay}, M::Wood);
}

void buildStoneBridge(Destruction& d, glm::vec3 at, float span, float floor) {
    d.site("Stone bridge", at);
    Kit k{d, at};
    constexpr int n = 3;
    const float bay = span / f(n);
    for (int i = 0; i <= n; ++i) k.add(Kit::desc("Bridge pier", at + glm::vec3(0, (floor - 0.5f) * 0.5f, (f(i) - f(n) * 0.5f) * bay), {8.4f, -0.5f - floor, 1.2f}, M::Concrete), true);
    for (int i = 0; i < n; ++i) for (int q = 0; q < 4; ++q) k.part("Bridge deck", {(f(q) - 1.5f) * 2.1f, -0.25f, mid(i, n) * bay}, {2.1f, 0.5f, bay}, M::Concrete);
    for (float x : {-1.0f, 1.0f}) for (int i = 0; i < n * 2; ++i) k.part("Stone wall", {x * 4.05f, 0.45f, mid(i, n * 2) * bay * 0.5f}, {0.3f, 0.9f, bay * 0.5f}, M::Stone);
}

void addFence(Destruction& d, glm::vec3 from, glm::vec3 to) {
    Kit k{d, {0, 0, 0}};
    const glm::vec3 v = to - from;
    const int n = std::max(1, static_cast<int>(glm::length(v) / 2.6f));
    const bool alongX = std::abs(v.x) > std::abs(v.z);
    for (int i = 0; i <= n; ++i) {
        const glm::vec3 p = from + v * (f(i) / f(n));
        ObjectDesc o = Kit::desc("Fence post", p + glm::vec3(0, 0.45f, 0), {0.13f, 1.3f, 0.13f}, M::Wood);
        k.add(o, true);
    }
    const float step = glm::length(v) / f(n);
    for (int i = 0; i < n; ++i) for (float y : {0.45f, 0.90f}) {
        const glm::vec3 p = from + v * ((f(i) + 0.5f) / f(n)) + glm::vec3(0, y, 0);
        k.part("Fence rail", p, alongX ? glm::vec3(step - 0.13f, 0.12f, 0.06f) : glm::vec3(0.06f, 0.12f, step - 0.13f), M::Wood);
    }
}

void addPine(Destruction& d, glm::vec3 at, float size) {
    Kit k{d, at};
    k.soil({0, 0, 0}, {0.8f, 0.6f, 0.8f}, 0.02f);
    const float trunk = 1.5f * size;
    ObjectDesc t = Kit::desc("Tree trunk", at + glm::vec3(0, 0.02f + trunk * 0.5f, 0), {0.3f * size, trunk, 0.3f * size}, M::Wood);
    t.tint = {0.95f, 0.78f, 0.66f};
    t.surface = static_cast<int>(Surface::Bark);
    t.shape = ShapeKind::Cylinder;
    ObjectId below = k.add(t);
    float y = 0.02f + trunk;
    for (int i = 0; i < 3; ++i) {
        const float w = (2.6f - 0.75f * f(i)) * size, h = 2.0f * size;
        ObjectDesc o = Kit::desc("Tree crown", at + glm::vec3(0, y + h * 0.42f, 0), {w, h, w}, M::Wood);
        o.shape = ShapeKind::Rock;
        o.fill = 0.012f;
        o.surface = static_cast<int>(Surface::Needles);
        o.tint = glm::vec3(0.035f, 0.115f, 0.055f) * (1 + 0.25f * f(i));
        const ObjectId id = k.add(o);
        d.join(below, id, grip::Nailed, size);
        below = id;
        y += h * 0.55f;
    }
}

void addWell(Destruction& d, glm::vec3 at) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {2.4f, 0.4f, 2.4f}, 0.05f);
    for (float e : {-1.0f, 1.0f}) { k.part("Stone wall", {0, 0.5f, e * 0.8f}, {1.9f, 0.9f, 0.3f}, M::Stone); k.part("Stone wall", {e * 0.8f, 0.5f, 0}, {0.3f, 0.9f, 1.3f}, M::Stone); }
    for (float e : {-1.0f, 1.0f}) k.part("Post", {e * 0.8f, 0.95f + 0.7f, 0}, {0.14f, 1.4f, 0.14f}, M::Wood);
    k.part("Beam", {0, 2.42f, 0}, {1.9f, 0.14f, 0.14f}, M::Wood);
    k.course("Roof", {0, 2.49f + 0.1f, 0}, {2.4f, 0.2f, 1.8f}, {2.0f, 1.0f}, M::Wood, {0.30f, 0.10f, 0.07f}, 0.4f);
}
} // namespace fr
