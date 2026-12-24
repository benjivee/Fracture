#include "game/interiors.h"
#include "game/kit.h"
#include "game/structures.h"
#include <algorithm>

namespace fr {
namespace {
using M = MaterialId;
} // namespace

void buildFactory(Destruction& d, glm::vec3 at) {
    d.site("Factory", at);
    Kit k{d, at};
    constexpr int nx = 3, nz = 2, storeys = 3;
    constexpr float bay = 4, col = 0.38f, slab = 0.2f, tall = 2.9f, deep = 0.32f, wide = 0.18f, thick = 0.12f, base = 0.15f;
    const glm::vec3 paint(0.10f, 0.22f, 0.30f);
    auto X = [&](int i) { return (static_cast<float>(i) - nx * 0.5f) * bay; };
    auto Z = [&](int i) { return (static_cast<float>(i) - nz * 0.5f) * bay; };
    k.ground({nx * bay + 1, 0.5f, nz * bay + 1});
    for (int s = 0; s < storeys; ++s) {
        const float y = base + (tall + slab) * static_cast<float>(s), top = y + tall;
        const int stairs = s % 2;
        Column own[2];
        for (int i = 0; i <= nx; ++i) for (int j = 0; j <= nz; ++j) { const ObjectId id = k.part("Column", {X(i), y + tall * 0.5f, Z(j)}, {col, tall, col}, M::Concrete); if (j == nz && (i == stairs || i == stairs + 1)) own[i - stairs] = {id, col, i == 0 || i == nx}; }
        for (int i = 0; i < nx; ++i) for (int j = 0; j <= nz; ++j) k.bar("Beam", {X(i) + bay * 0.5f, top - deep * 0.5f, Z(j)}, {bay - col, deep, wide}, paint);
        for (int i = 0; i <= nx; ++i) for (int j = 0; j < nz; ++j) k.bar("Beam", {X(i), top - deep * 0.5f, Z(j) + bay * 0.5f}, {wide, deep, bay - col}, paint);
        addStairBay(k, {X(stairs) + bay * 0.5f, y, Z(nz - 1) + bay * 0.5f}, bay, tall, slab, col * 0.5f + 0.06f, stairs ? -1.0f : 1.0f, 0, own[0], own[1]);
        for (int i = 0; i < nx; ++i) for (int j = 0; j < nz; ++j) if (i != stairs || j != nz - 1) k.part("Floor", {X(i) + bay * 0.5f, top + slab * 0.5f, Z(j) + bay * 0.5f}, {bay, slab, bay}, M::Concrete);
        // Outer walls: a brick band with a wide window above it, or brick all the way up.
        const float room = tall - deep, clear = bay - col, low = 0.9f;
        for (int side = 0; side < 4; ++side)
            for (int i = 0; i < (side < 2 ? nx : nz); ++i) {
                const bool alongX = side < 2;
                const float out = side % 2 ? 1.0f : -1.0f;
                const float across = out * ((alongX ? nz : nx) * bay * 0.5f - thick * 0.5f), mid = (alongX ? X(i) : Z(i)) + bay * 0.5f;
                auto put = [&](const char* name, float t, float h, float w, float hgt, float th, M m) {
                    k.part(name, alongX ? glm::vec3(mid + t, y + h, across) : glm::vec3(across, y + h, mid + t), alongX ? glm::vec3(w, hgt, th) : glm::vec3(th, hgt, w), m);
                };
                if (s == 0 && side == 2 && i == 0) continue;                              // the way in, from the road
                if (s == 0 && side == 1 && i == 1) continue;
                const bool solid = (side + i + s) % 4 == 3;
                const int rows = solid ? 3 : 1;
                const float h = solid ? room / 3 : low;
                for (int r = 0; r < rows; ++r) for (int q = 0; q < 2; ++q)
                    put("Brickwork", (static_cast<float>(q) - 0.5f) * clear * 0.5f, (static_cast<float>(r) + 0.5f) * h, clear * 0.5f, h, thick, M::Brick);
                if (!solid) for (int q = 0; q < 2; ++q) put("Window", (static_cast<float>(q) - 0.5f) * clear * 0.5f, low + (room - low) * 0.5f, clear * 0.5f, room - low, 0.02f, M::Glass);
            }
    }
}

WarehouseDoor buildWarehouse(Destruction& d, glm::vec3 at, const char* name) {
    d.site(name, at);
    Kit k{d, at};
    constexpr int bays = 6;
    constexpr float bay = 4, half = 6, col = 0.24f, base = 0.15f, tall = 5.0f, deep = 0.34f, low = 1.0f, thick = 0.14f;
    const glm::vec3 frame(0.55f, 0.10f, 0.05f), wall(0.36f, 0.46f, 0.52f), roof(0.60f, 0.62f, 0.62f);
    auto X = [&](int i) { return (static_cast<float>(i) - bays * 0.5f) * bay; };
    k.ground({bays * bay + 0.8f, 0.5f, 2 * half + 0.8f});
    WarehouseDoor out{kNoObject, kNoObject, {0, 0, 0}};
    for (int i = 0; i <= bays; ++i) for (float z : {-half, 0.0f, half}) k.bar("Column", {X(i), base + tall * 0.5f, z}, {col, tall, col}, frame);
    for (int i = 0; i <= bays; ++i) for (float z : {-half * 0.5f, half * 0.5f}) k.bar("Rafter", {X(i), base + tall - deep * 0.5f, z}, {0.18f, deep, half - col}, frame);
    for (int i = 0; i < bays; ++i) for (float z : {-half, 0.0f, half}) {
        const ObjectId b = k.bar("Beam", {X(i) + bay * 0.5f, base + tall - deep * 0.5f, z}, {bay - col, deep, 0.18f}, frame);
        if (i == 3 && z < 0) out.lintel = b;
    }
    for (int i = 0; i < bays; ++i) for (int j = 0; j < 4; ++j) k.sheet("Roof sheet", {X(i) + bay * 0.5f, base + tall + 0.03f, (static_cast<float>(j) - 1.5f) * 3}, {bay, 0.06f, 3}, roof);
    // Walls: brick up to a metre, sheet metal above, and a row of high windows at the back.
    const float upper = tall - deep - low, clear = bay - col;
    for (int side = 0; side < 2; ++side) for (int i = 0; i < bays; ++i) {
        const float z = side ? half : -half, x = X(i) + bay * 0.5f;
        if (!side && i == 3) continue;                                                    // the big door
        if (side && i == 1) continue;                                                     // a way out at the back
        for (int q = 0; q < 2; ++q) k.part("Brickwork", {x + (static_cast<float>(q) - 0.5f) * clear * 0.5f, base + low * 0.5f, z}, {clear * 0.5f, low, thick}, M::Brick);
        const float glass = side ? 1.0f : 0.0f;
        k.sheet("Wall sheet", {x, base + low + (upper - glass) * 0.5f, z}, {clear, upper - glass, 0.05f}, wall);
        if (side) k.part("Window", {x, base + low + upper - glass * 0.5f, z}, {clear, glass, 0.03f}, M::Glass);
    }
    for (float x : {-bays * bay * 0.5f, bays * bay * 0.5f}) for (int j = 0; j < 2; ++j) {
        const float z = (static_cast<float>(j) - 0.5f) * half, wide = half - col;
        for (int q = 0; q < 3; ++q) k.part("Brickwork", {x, base + low * 0.5f, z + (static_cast<float>(q) - 1) * wide / 3}, {thick, low, wide / 3}, M::Brick);
        for (int q = 0; q < 2; ++q) k.sheet("Wall sheet", {x, base + low + upper * 0.5f, z + (static_cast<float>(q) - 0.5f) * wide * 0.5f}, {0.05f, upper, wide * 0.5f}, wall);
    }
    // The door is not part of the load path: it hangs from the beam above it.
    out.slide = {-(bay + 0.05f), 0, 0};
    return out;
}

void buildBrickHouse(Destruction& d, const char* name, glm::vec3 at, int longSide, int shortSide, float front, glm::vec3 brick) {
    d.site(name, at);
    Kit k{d, at, front, brick};
    constexpr float w = 1.25f, h = 0.80f, t = 0.22f, base = 0.15f;
    constexpr int rows = 4;
    const float L = static_cast<float>(longSide) * w, D = static_cast<float>(shortSide) * w + 2 * t, z0 = D * 0.5f - t * 0.5f;
    k.ground({L + 0.6f, 0.5f, D + 0.6f});
    const int door = longSide / 2 - 1;
    for (int r = 0; r < rows; ++r) {
        const float y = base + (static_cast<float>(r) + 0.5f) * h;
        for (float side : {-1.0f, 1.0f})
            for (int i = 0; i < longSide; ++i) {
                const float x = (static_cast<float>(i) - static_cast<float>(longSide - 1) * 0.5f) * w;
                const bool street = side < 0;
                if (street && (i == door || i == door + 1) && r < rows - 1) continue;
                if (street && r == rows - 1 && i >= door - 1 && i <= door + 2) {           // a concrete beam over the opening
                    if (i == door - 1) k.part("Lintel", {x + 1.5f * w, y, side * z0}, {4 * w, h, t}, M::Concrete);
                    continue;
                }
                const bool window = r == 1 && (street ? i % 3 == 0 : i % 2 == 1);
                k.part(window ? "Window" : "Brickwork", {x, y, side * z0}, {w, h, window ? 0.03f : t}, window ? M::Glass : M::Brick);
            }
        for (float side : {-1.0f, 1.0f})
            for (int i = 0; i < shortSide; ++i)
                k.part("Brickwork", {side * (L * 0.5f - t * 0.5f), y, (static_cast<float>(i) - static_cast<float>(shortSide - 1) * 0.5f) * w}, {t, h, w}, M::Brick);
    }
    const float top = base + rows * h;
    for (int i = 0; i <= longSide; ++i) {
        const float x = std::clamp((static_cast<float>(i) - static_cast<float>(longSide) * 0.5f) * w, -L * 0.5f + 0.07f, L * 0.5f - 0.07f);
        k.part("Rafter", {x, top + 0.14f, 0}, {0.14f, 0.28f, D}, M::Wood);
    }
    for (int i = 0; i < longSide / 2; ++i) for (int j = 0; j < 3; ++j)
        k.part("Roof deck", {(static_cast<float>(i) - static_cast<float>(longSide / 2 - 1) * 0.5f) * 2 * w, top + 0.28f + 0.025f, (static_cast<float>(j) - 1) * D / 3}, {2 * w, 0.05f, D / 3}, M::Wood);
}

// Posts, plates, boards and a boarded roof, all of it wood.
void buildBarn(Destruction& d, glm::vec3 at, const char* name) {
    d.site(name, at);
    Kit k{d, at};
    constexpr float L = 8, D = 6, tall = 3, post = 0.2f, base = 0.15f, bay = L / 3;
    const glm::vec3 red(0.42f, 0.09f, 0.05f);
    k.ground({L + 0.8f, 0.5f, D + 0.8f});
    for (float z : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i) k.part("Post", {(static_cast<float>(i) - 1.5f) * bay, base + tall * 0.5f, z * D * 0.5f}, {post, tall, post}, M::Wood);
    for (float x : {-1.0f, 1.0f}) k.part("Post", {x * L * 0.5f, base + tall * 0.5f, 0}, {post, tall, post}, M::Wood);
    for (int r = 0; r < 3; ++r) {
        const float h = tall / 3, y = base + (static_cast<float>(r) + 0.5f) * h;
        for (float z : {-1.0f, 1.0f}) for (int i = 0; i < 3; ++i) if (z > 0 || i != 1 || r == 2) k.painted("Boards", {(static_cast<float>(i) - 1) * bay, y, z * D * 0.5f}, {bay - post, h, 0.06f}, M::Wood, red);
        for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.painted("Boards", {x * L * 0.5f, y, z * D * 0.25f}, {0.06f, h, D * 0.5f - post}, M::Wood, red);
    }
    const float top = base + tall;
    for (float z : {-1.0f, 1.0f}) for (int i = 0; i < 3; ++i) k.part("Beam", {(static_cast<float>(i) - 1) * bay, top + 0.11f, z * D * 0.5f}, {bay, 0.22f, post}, M::Wood);
    for (int i = 0; i < 7; ++i) k.part("Rafter", {(static_cast<float>(i) - 3) * (L / 6 - 0.03f), top + 0.22f + 0.13f, 0}, {0.13f, 0.26f, D + 0.4f}, M::Wood);
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 4; ++j) k.part("Roof deck", {(static_cast<float>(i) - 1) * bay, top + 0.48f + 0.025f, (static_cast<float>(j) - 1.5f) * (D + 0.4f) / 4}, {bay, 0.05f, (D + 0.4f) / 4}, M::Wood);
}

void buildChimney(Destruction& d, glm::vec3 at) {
    d.site("Chimney", at);
    Kit k{d, at};
    constexpr float wide = 1.8f, t = 0.26f, h = 0.9f, base = 0.15f, side = wide - t, off = (wide - t) * 0.5f, shift = t * 0.5f;
    k.ground({3, 0.6f, 3});
    for (int r = 0; r < 16; ++r) {
        const float y = base + (static_cast<float>(r) + 0.5f) * h;
        // Four panels go round like a pinwheel. Every other layer goes round the other way, so the corners interlock.
        const float s = r % 2 ? -shift : shift;
        k.part("Brickwork", {s, y, off}, {side, h, t}, M::Brick);
        k.part("Brickwork", {-s, y, -off}, {side, h, t}, M::Brick);
        k.part("Brickwork", {off, y, -s}, {t, h, side}, M::Brick);
        k.part("Brickwork", {-off, y, s}, {t, h, side}, M::Brick);
    }
}

void buildWaterTower(Destruction& d, glm::vec3 at) {
    d.site("Water tower", at);
    Kit k{d, at};
    constexpr float leg = 0.24f, tier = 3.4f, out = 1.6f, base = 0.15f, deep = 0.22f;
    const glm::vec3 paint(0.12f, 0.30f, 0.24f);
    k.ground({4.4f, 0.5f, 4.4f});
    for (int s = 0; s < 2; ++s) {
        const float y = base + tier * static_cast<float>(s);
        for (float x : {-out, out}) for (float z : {-out, out}) k.bar("Leg", {x, y + tier * 0.5f, z}, {leg, tier, leg}, paint);
        for (float e : {-out, out}) {
            k.bar("Beam", {0, y + tier - deep * 0.5f, e}, {2 * out - leg, deep, 0.14f}, paint);
            k.bar("Beam", {e, y + tier - deep * 0.5f, 0}, {0.14f, deep, 2 * out - leg}, paint);
        }
    }
    const float top = base + 2 * tier;
    k.part("Platform", {0, top + 0.1f, 0}, {4, 0.2f, 4}, M::Concrete);
    ObjectDesc tank = Kit::desc("Water tank", at + glm::vec3(0, top + 0.2f + 1.5f, 0), {3.3f, 3.0f, 3.3f}, M::Steel);
    tank.shape = ShapeKind::Cylinder;
    tank.fill = 0.05f;                                       // steel shell, about 10 tonnes with some water left
    tank.surface = static_cast<int>(Surface::PaintedMetal);
    tank.tint = {0.55f, 0.60f, 0.58f};
    k.add(tank);
}
} // namespace fr
