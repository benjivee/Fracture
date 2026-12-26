#include "game/shapes.h"
#include "game/interiors.h"
#include "game/kit.h"
#include "game/structures.h"
#include <algorithm>
#include <string_view>

namespace fr {
namespace {
using M = MaterialId;
} // namespace

namespace {
// ---------------------------------------------------------------- what makes one house different from the next
enum class Extra { None, Porch, Turret, Wing, Chimney, Glasshouse, Dormers, Garage, Loft, Bay, Veranda, Apse };
struct House { const char* name; Roof roof; float high; glm::vec3 tiles; Extra first, second; float side; };      // side: -1 left, 1 right
const House& houseOf(std::string_view name) {
    static const glm::vec3 red(0.34f, 0.12f, 0.08f), slate(0.15f, 0.17f, 0.20f), brown(0.24f, 0.15f, 0.09f), green(0.12f, 0.24f, 0.18f), thatch(0.46f, 0.36f, 0.18f), blue(0.14f, 0.24f, 0.36f), rust(0.42f, 0.20f, 0.08f), grey(0.36f, 0.37f, 0.36f), sand(0.44f, 0.32f, 0.19f);
    static const House all[] = {
        {"Workshop", Roof::Saw, 1.5f, grey, Extra::Garage, Extra::Chimney, 1}, {"Old gatehouse", Roof::Pyramid, 3.0f, slate, Extra::None, Extra::None, 1},
        {"House 1", Roof::Gable, 2.6f, red, Extra::Porch, Extra::Chimney, -1}, {"House 2", Roof::Hip, 2.2f, slate, Extra::Turret, Extra::Chimney, 1}, {"House 3", Roof::Gambrel, 3.0f, brown, Extra::Wing, Extra::Dormers, -1}, {"House 4", Roof::None, 2.0f, green, Extra::Glasshouse, Extra::Loft, 1},
        {"Maple house 1", Roof::Across, 3.2f, rust, Extra::Veranda, Extra::Chimney, 1}, {"Maple house 2", Roof::Mansard, 2.8f, slate, Extra::Bay, Extra::Chimney, -1}, {"Maple house 3", Roof::Saltbox, 2.8f, brown, Extra::Garage, Extra::Dormers, 1}, {"Maple house 4", Roof::Butterfly, 1.3f, grey, Extra::Glasshouse, Extra::Porch, -1},
        {"Maple house 5", Roof::Gable, 4.4f, green, Extra::Turret, Extra::Porch, -1}, {"Maple house 6", Roof::Hip, 3.0f, red, Extra::Wing, Extra::Bay, 1}, {"Maple house 7", Roof::Vault, 2.0f, blue, Extra::Garage, Extra::Chimney, -1}, {"Maple house 8", Roof::Pyramid, 4.0f, rust, Extra::Apse, Extra::Veranda, 1},
        {"Farmhouse", Roof::Gambrel, 3.4f, red, Extra::Veranda, Extra::Wing, 1}, {"Bakery", Roof::Mansard, 2.4f, rust, Extra::Bay, Extra::Garage, 1}, {"Village shop", Roof::Across, 2.6f, green, Extra::Porch, Extra::Garage, -1}, {"Village inn", Roof::Gable, 3.6f, thatch, Extra::Dormers, Extra::Turret, 1}, {"Cottage", Roof::Hip, 2.6f, thatch, Extra::Chimney, Extra::Glasshouse, -1}, {"Orchard house", Roof::None, 3.2f, blue, Extra::Loft, Extra::Veranda, 1},
        {"Guard house", Roof::Shed, 1.2f, sand, Extra::Bay, Extra::None, 1}, {"Barracks 1", Roof::Gable, 1.8f, sand, Extra::Porch, Extra::Chimney, 1}, {"Barracks 2", Roof::Vault, 2.0f, sand * 1.2f, Extra::Apse, Extra::None, -1}, {"Barracks 3", Roof::Gambrel, 2.0f, sand * 0.85f, Extra::Veranda, Extra::None, 1}, {"Fire house", Roof::Barrels, 1.6f, red, Extra::Turret, Extra::Garage, -1},
        {"Cinder house 1", Roof::Shed, 2.2f, slate, Extra::Porch, Extra::Loft, 1}, {"Cinder house 2", Roof::Gambrel, 3.2f, grey, Extra::Glasshouse, Extra::Chimney, 1}, {"Cinder house 3", Roof::Across, 3.4f, slate, Extra::Apse, Extra::Chimney, -1},
        {"Cinder house 4", Roof::Pyramid, 3.4f, brown, Extra::Garage, Extra::Bay, -1}, {"Cinder house 5", Roof::Mansard, 3.2f, rust, Extra::Turret, Extra::Veranda, -1}};
    for (const House& h : all) if (name == h.name) return h;
    return all[1];
}
// They stand beside the house or on it, on footings of their own.
void addExtra(Kit& k, Extra e, const House& h, float L, float D, float top, float deck) {
    constexpr float base = 0.15f;
    const float s = h.side, x = s * L * 0.5f, z = -D * 0.5f;
    const glm::vec3 white(0.82f, 0.80f, 0.75f);
    auto brick = [&](glm::vec3 at, glm::vec3 size) { k.part("Brickwork", at, size, M::Brick); };
    auto pane = [&](glm::vec3 at, glm::vec3 size) { k.part("Window", at, size, M::Glass); };
    // Three walls against the side of the house, or behind it, and a roof on them.
    auto room = [&](glm::vec3 mid, float wide, float deep, float high, int open, Roof roof, float up) {      // open: the side without a wall, 0 -x, 1 +x, 2 -z, 3 +z
        k.footing({mid.x, 0, mid.z}, {wide + 0.3f, 0.5f, deep + 0.3f}, base);
        constexpr float t = 0.2f;
        for (int side = 0; side < 4; ++side) if (side != open) {
            const bool alongZ = side < 2;
            const float o = (side % 2 ? 0.5f : -0.5f) * ((alongZ ? wide : deep) - t), len = alongZ ? deep - 2 * t : wide;
            for (int r = 0; r < 3; ++r) for (int q = 0; q < 2; ++q) {
                const float a = (static_cast<float>(q) - 0.5f) * len * 0.5f, y = base + (static_cast<float>(r) + 0.5f) * high / 3;
                const bool glass = r == 1 && q == side % 2;
                const glm::vec3 at = alongZ ? glm::vec3(mid.x + o, y, mid.z + a) : glm::vec3(mid.x + a, y, mid.z + o), size = alongZ ? glm::vec3(glass ? 0.03f : t, high / 3, len * 0.5f) : glm::vec3(len * 0.5f, high / 3, glass ? 0.03f : t);
                if (glass) pane(at, size); else brick(at, size);
            }
        }
        for (int i = 0; i < 3; ++i) k.part("Rafter", {mid.x + (static_cast<float>(i) - 1) * (wide * 0.5f - 0.1f), base + high + 0.1f, mid.z}, {0.14f, 0.2f, deep}, M::Wood);
        addRoof(k, roof, {mid.x, base + high + 0.2f, mid.z}, wide + 0.2f, deep + 0.2f, up, h.tiles * 0.9f, false, 1);
    };
    switch (e) {
    case Extra::None: break;
    case Extra::Porch: case Extra::Veranda: {
        const float wide = e == Extra::Porch ? 3.4f : L, deep = e == Extra::Porch ? 1.6f : 2.0f, zp = z - 0.32f - deep * 0.5f, high = 2.45f;
        const int n = e == Extra::Porch ? 2 : 4;
        k.footing({e == Extra::Porch ? 0.0f : 0.0f, 0, zp}, {wide, 0.4f, deep}, base - 0.02f);
        for (int i = 0; i < n; ++i) for (float q : {-1.0f, 1.0f}) k.painted("Post", {(static_cast<float>(i) / static_cast<float>(n - 1) - 0.5f) * (wide - 0.3f), base - 0.02f + high * 0.5f, zp + q * (deep * 0.5f - 0.15f)}, {0.15f, high, 0.15f}, M::Wood, white);
        for (float q : {-1.0f, 1.0f}) k.painted("Beam", {0, base - 0.02f + high + 0.09f, zp + q * (deep * 0.5f - 0.15f)}, {wide, 0.18f, 0.16f}, M::Wood, white);
        addRoof(k, e == Extra::Porch ? Roof::Across : Roof::Shed, {0, base - 0.02f + high + 0.18f, zp}, wide + 0.3f, deep + 0.2f, e == Extra::Porch ? 0.9f : 0.5f, h.tiles, false, e == Extra::Porch ? 1 : 2);
        if (e == Extra::Veranda) for (int i = 0; i < 3; i += 2) k.painted("Rail", {(static_cast<float>(i) - 1) * (wide - 0.3f) / 3, base + 0.75f, zp - deep * 0.5f + 0.15f}, {(wide - 0.3f) / 3 - 0.15f, 0.12f, 0.08f}, M::Wood, white);
        break;
    }
    case Extra::Turret: case Extra::Apse: {                  // a round tower at a corner, or a round room at the side
        const bool tower = e == Extra::Turret;
        const float r = tower ? 1.25f : 1.9f, cx = x + s * (r + 0.08f), cz = tower ? z + 0.6f : 0;
        const int rows = tower ? 6 : 3;
        k.footing({cx, 0, cz}, {2 * r + 0.3f, 0.5f, 2 * r + 0.3f}, base);
        for (int i = 0; i < rows; ++i) {
            ObjectDesc o = Kit::desc("Round wall", k.place({cx, base + (static_cast<float>(i) + 0.5f) * 0.95f, cz}), {2 * r, 0.95f, 2 * r}, M::Brick);
            o.shape = ShapeKind::Cylinder;
            o.fill = 0.35f;
            o.tint = k.brick;
            k.add(o);
        }
        const float y = base + static_cast<float>(rows) * 0.95f;
        if (tower) { for (int i = 0; i < 8; ++i) { const float a = 0.7854f * static_cast<float>(i); k.painted("Window", {cx + std::cos(a) * r * 0.80f, y + 0.4f, cz + std::sin(a) * r * 0.80f}, {0.2f, 0.8f, 0.2f}, M::Wood, white); } addCone(k, {cx, y + 0.8f, cz}, r + 0.25f, 2.8f, h.tiles, 3); }
        else addDome(k, {cx, y, cz}, r + 0.1f, 1.2f, h.tiles, 3);
        break;
    }
    case Extra::Wing: room({-s * L * 0.22f, 0, D * 0.5f + 1.72f}, L * 0.5f, 3.4f, 2.7f, 2, Roof::Across, 1.8f); break;      // an L
    case Extra::Garage: room({x + s * 1.85f, 0, 0.3f}, 3.5f, 4.2f, 2.5f, 2, Roof::Shed, 0.7f); break;
    case Extra::Chimney:
        k.footing({x + s * 0.42f, 0, 0.5f}, {0.9f, 0.5f, 1.2f}, base);
        for (int i = 0; i < 7; ++i) brick({x + s * 0.42f, base + (static_cast<float>(i) + 0.5f) * 0.95f, 0.5f}, {i < 3 ? 0.76f : 0.6f, 0.95f, i < 3 ? 1.1f : 0.7f});
        break;
    case Extra::Glasshouse: {
        const float cx = x + s * 1.38f;
        k.footing({cx, 0, 0}, {2.7f, 0.4f, 3.4f}, base);
        for (float a : {-1.0f, 1.0f}) for (float b : {-1.0f, 0.0f, 1.0f}) k.painted("Post", {cx + a * 1.2f, base + 1.15f, b * 1.55f}, {0.08f, 2.3f, 0.08f}, M::Steel, white, 0, 0.5f);
        for (float b : {-1.0f, 0.0f, 1.0f}) k.painted("Beam", {cx, base + 2.35f, b * 1.55f}, {2.48f, 0.1f, 0.08f}, M::Steel, white, 0, 0.5f);
        for (float b : {-1.0f, 1.0f}) { pane({cx, base + 1.15f, b * 1.55f}, {2.3f, 2.28f, 0.03f}); pane({cx + s * 1.2f, base + 1.15f, b * 0.775f}, {0.03f, 2.28f, 1.45f}); k.course("Glass roof", {cx, base + 2.4f + 0.35f, b * 0.78f}, {2.5f, 0.7f, 1.56f}, {0.3f, 1.4f}, M::Glass, {0.55f, 0.65f, 0.68f}, 0.05f); }
        break;
    }
    case Extra::Dormers: for (float q : {-1.0f, 1.0f}) {     // small houses on the roof
        const float cx = q * L * 0.24f, cz = z + 0.75f;
        k.painted("Dormer", {cx, deck + 0.62f, cz}, {1.3f, 1.24f, 1.1f}, M::Wood, white, 0, 0.15f);
        pane({cx, deck + 0.70f, cz - 0.57f}, {0.9f, 0.8f, 0.03f});
        addRoof(k, Roof::Across, {cx, deck + 1.24f, cz}, 1.6f, 1.4f, 0.8f, h.tiles, false, 1);
        break;
    }
        break;
    case Extra::Loft:                                        // a wooden room on one half of the house
        for (float a : {-1.0f, 1.0f}) { k.painted("Boards", {s * L * 0.22f, deck + 1.1f, a * D * 0.30f}, {L * 0.5f, 2.2f, 0.12f}, M::Wood, {0.46f, 0.30f, 0.16f}); k.painted("Boards", {s * L * 0.22f + a * (L * 0.25f - 0.06f), deck + 1.1f, 0}, {0.12f, 2.2f, D * 0.6f - 0.12f}, M::Wood, {0.52f, 0.34f, 0.18f}); }
        pane({s * L * 0.22f, deck + 1.2f, -D * 0.30f - 0.09f}, {1.6f, 1.1f, 0.03f});
        addRoof(k, Roof::Shed, {s * L * 0.22f, deck + 2.2f, 0}, L * 0.5f + 0.3f, D * 0.6f + 0.4f, 0.9f, h.tiles, false, 1);
        break;
    case Extra::Bay: {                                       // a bay window beside the door
        const float cx = -s * (L * 0.5f - 0.95f), cz = z - 0.55f;
        k.footing({cx, 0, cz}, {1.9f, 0.4f, 1.1f}, base);
        brick({cx, base + 0.4f, cz}, {1.7f, 0.8f, 0.9f});
        for (float a : {-1.0f, 1.0f}) k.painted("Post", {cx + a * 0.78f, base + 1.5f, cz - 0.36f}, {0.12f, 1.4f, 0.12f}, M::Wood, white);
        pane({cx, base + 1.5f, cz - 0.38f}, {1.42f, 1.38f, 0.03f});
        for (float a : {-1.0f, 1.0f}) pane({cx + a * 0.80f, base + 1.5f, cz + 0.06f}, {0.03f, 1.38f, 0.70f});
        k.course("Bay roof", {cx, base + 2.5f, cz}, {1.9f, 0.6f, 1.05f}, {1.1f, 0.5f}, M::Wood, h.tiles, 0.15f);
        break;
    }
    }
    (void)top;
}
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
    addRoof(k, Roof::Saw, {0, base + (tall + slab) * storeys, 0}, nx * bay, nz * bay, 1.9f, {0.34f, 0.16f, 0.10f}, true, nx);      // the lights of a works
}

WarehouseDoor buildWarehouse(Destruction& d, glm::vec3 at, const char* name) {
    d.site(name, at);
    Kit k{d, at};
    constexpr int bays = 6;
    constexpr float bay = 4, half = 6, col = 0.24f, base = 0.15f, tall = 5.0f, deep = 0.34f, low = 1.0f, thick = 0.14f;
    struct Look { const char* name; Roof roof; float high; glm::vec3 tiles, wall, frame; };
    static const Look looks[] = {{"Warehouse", Roof::Gable, 2.4f, {0.60f, 0.62f, 0.62f}, {0.36f, 0.46f, 0.52f}, {0.55f, 0.10f, 0.05f}}, {"North shed", Roof::Barrels, 1.5f, {0.30f, 0.44f, 0.50f}, {0.50f, 0.28f, 0.16f}, {0.16f, 0.20f, 0.24f}},
                                 {"South shed", Roof::Shed, 2.6f, {0.52f, 0.30f, 0.18f}, {0.24f, 0.40f, 0.34f}, {0.60f, 0.42f, 0.10f}}, {"Tank workshop", Roof::Mansard, 2.8f, {0.42f, 0.31f, 0.19f}, {0.56f, 0.42f, 0.27f}, {0.20f, 0.16f, 0.11f}},
                                 {"Bus depot", Roof::Butterfly, 1.9f, {0.62f, 0.48f, 0.12f}, {0.66f, 0.62f, 0.52f}, {0.10f, 0.24f, 0.40f}}};
    const Look* found = looks;
    for (const Look& l : looks) if (std::string_view(name) == l.name) found = &l;
    const Look& own = *found;
    const glm::vec3 frame = own.frame, wall = own.wall;
    auto X = [&](int i) { return (static_cast<float>(i) - bays * 0.5f) * bay; };
    k.ground({bays * bay + 0.8f, 0.5f, 2 * half + 0.8f});
    WarehouseDoor out{kNoObject, kNoObject, {0, 0, 0}};
    for (int i = 0; i <= bays; ++i) for (float z : {-half, 0.0f, half}) k.bar("Column", {X(i), base + tall * 0.5f, z}, {col, tall, col}, frame);
    for (int i = 0; i <= bays; ++i) for (float z : {-half * 0.5f, half * 0.5f}) k.bar("Rafter", {X(i), base + tall - deep * 0.5f, z}, {0.18f, deep, half - col}, frame);
    for (int i = 0; i < bays; ++i) for (float z : {-half, 0.0f, half}) {
        const ObjectId b = k.bar("Beam", {X(i) + bay * 0.5f, base + tall - deep * 0.5f, z}, {bay - col, deep, 0.18f}, frame);
        if (i == 3 && z < 0) out.lintel = b;
    }
    addRoof(k, own.roof, {0, base + tall, 0}, bays * bay, 2 * half, own.high, own.tiles, true, bays);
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
    const House& own = houseOf(name);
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
    const float deck = top + 0.33f;
    addRoof(k, own.roof, {0, deck, 0}, L + 0.5f, D + 0.7f, own.high, own.tiles, false, longSide / 3);
    addExtra(k, own.first, own, L, D, top, deck);
    addExtra(k, own.second, own, L, D, top, deck);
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
    const std::string_view own = name;
    const Roof roof = own == "Hay barn" ? Roof::Vault : own == "Old barn" ? Roof::Saltbox : own == "Sulphur barn" ? Roof::Hip : Roof::Gambrel;
    addRoof(k, roof, {0, top + 0.53f, 0}, L + 0.3f, D + 0.4f, roof == Roof::Vault ? 2.2f : 2.7f, own == "Old barn" ? glm::vec3(0.30f, 0.27f, 0.22f) : own == "Hay barn" ? glm::vec3(0.38f, 0.42f, 0.40f) : glm::vec3(0.17f, 0.18f, 0.20f), false, 3);
    if (own == "Hay barn") {                                 // a silo beside it
        k.footing({L * 0.5f + 2.0f, 0, 0}, {3.4f, 0.7f, 3.4f}, base);
        for (int i = 0; i < 4; ++i) k.drum("Silo", {L * 0.5f + 2.0f, base + 1.8f * static_cast<float>(i), 0}, 1.5f, 1.5f, 1.8f, M::Steel, glm::vec3(0.60f, 0.63f, 0.64f) * (i % 2 ? 0.92f : 1.0f), 0.02f);
        addDome(k, {L * 0.5f + 2.0f, base + 7.2f, 0}, 1.5f, 1.0f, {0.60f, 0.63f, 0.64f}, 3, false);
    }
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
