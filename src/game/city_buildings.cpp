#include "game/city_buildings.h"
#include "game/interiors.h"
#include "game/kit.h"
#include "game/shapes.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kBase = 0.15f;                               // top of a foundation
constexpr glm::vec3 kDark(0.05f, 0.055f, 0.06f), kGrey(0.30f, 0.32f, 0.34f);
float half(int i) { return static_cast<float>(i) - 0.5f; }   // -0.5, 0.5: the two halves of a bay
// A row of houses side by side, straight or round a bend, with a kit for each house and for each wall between two of them.
struct Row {
    Kit k;
    int n;
    float w, turn, radius, shift;
    Row(const Kit& kit, int houses, float wide, const RowLook& look) : k(kit), n(houses), w(wide), turn(look.bend / static_cast<float>(houses)), radius(look.bend != 0 ? wide * static_cast<float>(houses) / look.bend : 0), shift(look.shift) {}
    Kit at(float i) const {                                  // i: houses from the left end
        const float a = (i - static_cast<float>(n) * 0.5f) * turn;
        if (radius == 0) return k.at({(i - static_cast<float>(n) * 0.5f) * w, 0, 0}, 0);
        return k.at({std::sin(a) * radius, 0, (std::cos(a) - std::cos(static_cast<float>(n) * 0.25f * turn)) * radius}, a * k.front);
    }
    Kit house(int i) const { Kit h = at(static_cast<float>(i) + 0.5f); h.c = h.place({0, 0, i % 2 ? shift * 0.5f : -shift * 0.5f}); return h; }
    Kit wall(int i) const { Kit h = at(static_cast<float>(i)); if (i == 0 || i == n) h.c = h.place({0, 0, (i ? n - 1 : 0) % 2 ? shift * 0.5f : -shift * 0.5f}); return h; }
    float scale(float z) const { return radius == 0 ? 1.0f : 1 + z / radius; }      // how much wider a house is that far from its middle
    ObjectDesc slab(const Kit& h, glm::vec3 mid, glm::vec3 size) const {      // wider on the outside of the bend
        ObjectDesc o = Kit::desc("Floor", h.place(mid), size, MaterialId::Concrete);
        if (radius == 0) return o;
        o.size.x *= 1 + mid.z / radius;
        o.word = Kit::wedge(-size.z * 0.5f / radius * h.front);
        return o;
    }
};
} // namespace

void buildFrameHouse(Destruction& d, const FrameSpec& s, glm::vec3 at, float front) {
    const int own = d.site(s.name, at);
    Kit k{d, at, front};
    constexpr float tall = 2.9f, slab = 0.2f, deep = 0.36f, wide = 0.20f;
    const float room = tall - deep, L = static_cast<float>(s.nx) * s.bay, D = static_cast<float>(s.nz) * s.bay;
    auto X = [&](int i) { return static_cast<float>(i) * s.bay - L * 0.5f; };
    auto Z = [&](int i) { return static_cast<float>(i) * s.bay - D * 0.5f; };
    // Columns in the middle carry twice the floor of those at the edge, and four times that of a corner. Each is as
    // thick as its load asks for, so they all give equally and the beams between them stay level.
    auto thickness = [&](int i, int j) {
        const int edges = (i == 0 || i == s.nx) + (j == 0 || j == s.nz);
        return s.col * (edges == 0 ? 1.0f : edges == 1 ? 0.78f : 0.62f);
    };
    struct Gap { float mid, clear; };                        // the space between two neighbouring columns
    auto gap = [&](int i, int j, bool alongX) {
        const float a = thickness(i, j) * 0.5f, b = (alongX ? thickness(i + 1, j) : thickness(i, j + 1)) * 0.5f;
        return Gap{(alongX ? X(i) : Z(j)) + s.bay * 0.5f + (a - b) * 0.5f, s.bay - a - b};
    };
    k.ground({L + 1, 0.5f, D + 1});
    std::vector<Furniture> inside;
    const int deepIn = s.facade == Facade::Glass ? 1 : s.facade == Facade::Banded ? 2 : 0;      // the middle of the frame, which mirror glass hides
    for (int f = 0; f < s.storeys; ++f) {
        const float y = kBase + (tall + slab) * static_cast<float>(f), top = y + tall;
        const int stairs = f % 2;                            // they change bays from floor to floor, always along the back
        Column col[2];
        for (int i = 0; i <= s.nx; ++i) for (int j = 0; j <= s.nz; ++j) {
            const float c = thickness(i, j);
            ObjectDesc o = Kit::desc("Column", k.place({X(i), y + tall * 0.5f, Z(j)}), {c, tall, c}, M::Concrete);
            if (i > 0 && i < s.nx && j > 0 && j < s.nz) o.inside = deepIn;
            const ObjectId id = k.add(o);
            if (j == s.nz && (i == stairs || i == stairs + 1)) col[i - stairs] = {id, c, i == 0 || i == s.nx};
        }
        for (int i = 0; i < s.nx; ++i) for (int j = 0; j <= s.nz; ++j) { const Gap g = gap(i, j, true); k.bar("Beam", {g.mid, top - deep * 0.5f, Z(j)}, {g.clear, deep, wide}, s.steel, j > 0 && j < s.nz ? deepIn : 0); }
        for (int i = 0; i <= s.nx; ++i) for (int j = 0; j < s.nz; ++j) { const Gap g = gap(i, j, false); k.bar("Beam", {X(i), top - deep * 0.5f, g.mid}, {wide, deep, g.clear}, s.steel, i > 0 && i < s.nx ? deepIn : 0); }
        for (int i = 0; i < s.nx; ++i) for (int j = 0; j < s.nz; ++j) if (i != stairs || j != s.nz - 1) k.d.joinTouching(k.d.part(k.turned(Kit::desc("Floor", k.place({X(i) + s.bay * 0.5f, top + slab * 0.5f, Z(j) + s.bay * 0.5f}), {s.bay, slab, s.bay}, M::Concrete)), false), true, s.storeys > 4 ? &grip::Cleats : nullptr);      // a high frame settles more
        addStairBay(k, {X(stairs) + s.bay * 0.5f, y, Z(s.nz - 1) + s.bay * 0.5f}, s.bay, tall, slab, s.col * 0.39f + 0.06f, stairs ? -1.0f : 1.0f, deepIn, col[0], col[1]);
        if (s.facade == Facade::Glass || s.facade == Facade::Banded) {
            addRooms(k, s.nx, s.nz, {X(0), Z(0)}, s.bay, y, room, f, deepIn, [&](int i, int j, bool alongX) { const Gap g = gap(i, j, alongX); return Span{g.mid, g.clear}; });
            officeFloor(inside, k, s.nx, s.nz, {X(0), Z(0)}, s.bay, y, f, Item::Desk);
        }
        if (s.facade == Facade::None) continue;
        for (int side = 0; side < 4; ++side)
            for (int i = 0; i < (side < 2 ? s.nx : s.nz); ++i) {
                const bool alongX = side < 2;
                if (f == 0 && side == 0 && i == s.nx / 2) continue;                       // the way in
                const float thick = s.facade == Facade::Barrier ? 0.14f : 0.06f;
                const float across = (side % 2 ? 0.5f : -0.5f) * ((alongX ? D : L) - thick);
                const Gap g = alongX ? gap(i, side % 2 ? s.nz : 0, true) : gap(side % 2 ? s.nx : 0, i, false);
                const float mid = g.mid, clear = g.clear;
                auto spot = [&](float t, float h) { return alongX ? glm::vec3(mid + t, y + h, across) : glm::vec3(across, y + h, mid + t); };
                auto size = [&](float w, float h, float t) { return alongX ? glm::vec3(w, h, t) : glm::vec3(t, h, w); };
                if (s.facade == Facade::Barrier) { k.part("Barrier", spot(0, 0.5f), size(clear, 1.0f, thick), M::Concrete); continue; }
                const float low = s.facade == Facade::Banded ? 0.95f : 0;
                if (low > 0) k.sheet("Panel", spot(0, low * 0.5f), size(clear, low, thick), s.panel);
                for (int q = 0; q < 2; ++q) {
                    ObjectDesc o = Kit::desc("Window", k.place(spot(half(q) * clear * 0.5f, low + (room - low) * 0.5f)), size(clear * 0.5f, room - low, 0.02f), M::Glass);
                    if (s.facade == Facade::Glass) { o.tint = s.panel; o.surface = static_cast<int>(Surface::PaintedSmooth); }
                    k.add(o);
                }
            }
    }
    if (s.facade == Facade::Glass || s.facade == Facade::Banded) {                        // machinery on the roof
        const float y = kBase + (tall + slab) * static_cast<float>(s.storeys);
        k.sheet("Roof unit", {X(0) + s.bay * 0.5f, y + 0.8f, Z(0) + s.bay * 0.5f}, {2.4f, 1.6f, 2.4f}, {0.50f, 0.52f, 0.53f});
        k.sheet("Roof unit", {X(s.nx) - s.bay * 0.5f, y + 0.5f, Z(0) + s.bay * 0.5f}, {1.8f, 1.0f, 2.6f}, {0.42f, 0.45f, 0.47f});
    }
    if (s.facade == Facade::Glass) furnishTower(d, at, own, inside);
    else if (!inside.empty()) furnish(d, at, inside);
}

void buildFlats(Destruction& d, const char* name, glm::vec3 at, int cells, int storeys, glm::vec3 paint, float front, const RowLook& look) {
    d.site(name, at);
    Kit k{d, at, front};
    constexpr float cell = 4, deep = 4.5f, tall = 2.6f, slab = 0.2f, t = 0.18f, low = 0.9f;
    std::vector<Furniture> inside;
    const Row row(k, cells, cell, look);
    auto levels = [&](int i) { return i < 0 || i >= cells ? 0 : std::max(1, storeys - (look.less.empty() ? 0 : look.less[static_cast<size_t>(i) % look.less.size()])); };
    for (int i = 0; i < cells; ++i) { Kit h = row.house(i); h.footing({0, 0, 0}, {cell + (look.bend != 0 ? 0.9f : i == 0 || i == cells - 1 ? 1.0f : 0.0f), 0.5f, 2 * deep + 1}, kBase); }
    for (int f = 0; f < storeys; ++f) {
        const float y = kBase + (tall + slab) * static_cast<float>(f);
        // Walls between the flats have a doorway behind the middle of the house.
        constexpr float door = 1.1f, high = 2.1f, gone = 0.4f;
        const int hall = cells / 2, back = f % 2 == 0;       // the stairs are behind the front door: at the back of the house on even floors, at the front on odd ones
        ObjectId side[2]{kNoObject, kNoObject};
        for (int i = 0; i <= cells; ++i) for (int q = 0; q < 2; ++q) {
            if (f >= std::max(levels(i - 1), levels(i))) continue;
            Kit k = row.wall(i);
            constexpr float x = 0;
            const bool outer = f >= std::min(levels(i - 1), levels(i));
            const glm::vec3 colour = outer ? paint : glm::vec3(0.62f, 0.60f, 0.56f);
            ObjectId* const own = q == back && (i == hall || i == hall + 1) ? &side[i - hall] : nullptr;
            if (outer || q == 0) { const ObjectId id = k.painted("Wall", {x, y + tall * 0.5f, half(q) * deep}, {t, tall, deep}, M::Concrete, colour); if (own) *own = id; continue; }
            k.painted("Wall", {x, y + tall * 0.5f, gone * 0.5f}, {t, tall, gone}, M::Concrete, colour);
            const ObjectId id = k.painted("Wall", {x, y + tall * 0.5f, (gone + door + deep) * 0.5f}, {t, tall, deep - gone - door}, M::Concrete, colour);
            if (own) *own = id;
            k.painted("Wall", {x, y + (high + tall) * 0.5f, gone + door * 0.5f}, {t, tall - high, door}, M::Concrete, colour);
        }
        constexpr float strip = 1.62f;
        for (int i = 0; i < cells; ++i) for (int q = 0; q < 2; ++q) {
            if (f >= levels(i)) continue;
            Kit k = row.house(i);
            constexpr float x = 0;
            const float e = q ? 1.0f : -1.0f;
            const bool open = i == hall && q == back;
            const float wide = open ? deep - strip : deep;
            k.add(row.slab(k, {x, y + tall + slab * 0.5f, e * wide * 0.5f}, {cell, slab, wide}));
            if (open) for (float w : {-1.0f, 1.0f}) addPad(k, side[w > 0], {x + w * (cell * 0.5f * row.scale(e * (deep - strip * 0.5f)) - t * 0.25f), y + tall + slab * 0.5f, e * (deep - strip * 0.5f)}, {t * 0.5f, slab, strip});
            if (open) addSteps(k, {x, y, e * (deep - 0.16f - (strip - 0.21f) * 0.5f)}, {cell - t - 0.12f, strip - 0.21f}, tall + slab, back ? 1.0f : -1.0f);
        }
        for (int i = 0; i < cells; ++i) if (i != hall && f < levels(i)) {
            Kit k = row.house(i);
            constexpr float x = 0;
            addRoomWall(k, true, {x, y, -0.06f}, cell - t, tall, (i + f) % 2, 0, {0.70f, 0.66f, 0.58f});
            inside.push_back({Item::Bed, k.place({x + (i % 2 ? 0.6f : -0.6f), y, -deep * 0.62f}), true, false, k.turn});
            if ((i + f) % 2) inside.push_back({Item::Sofa, k.place({x, y, deep * 0.62f}), true, false, k.turn});
            else inside.push_back({Item::Table, k.place({x, y, deep * 0.6f}), true, false, k.turn});
        }
        for (float side : {-1.0f, 1.0f}) for (int i = 0; i < cells; ++i) {
            if (f == 0 && side < 0 && i == cells / 2) continue;                           // the front door
            if (f >= levels(i)) continue;
            Kit k = row.house(i);
            constexpr float x = 0;
            const float z = side * (deep - 0.07f), clear = cell - t;
            k.painted("Panel", {x, y + low * 0.5f, z}, {clear, low, 0.12f}, M::Concrete, (i + f) % 2 ? paint : glm::vec3(0.72f, 0.70f, 0.65f));
            for (int q = 0; q < 2; ++q) k.part("Window", {x + half(q) * clear * 0.5f, y + low + (tall - low) * 0.5f, z}, {clear * 0.5f, tall - low, 0.03f}, M::Glass);
        }
    }
    if (look.roof) for (int i = 0; i < cells; ++i) { Kit h = row.house(i); addRoof(h, static_cast<Roof>(look.roof), {0, kBase + (tall + slab) * static_cast<float>(levels(i)), 0}, cell, 2 * deep + 0.5f, look.high, look.tiles * (i % 2 ? 0.92f : 1.0f), false, 1); }
    furnish(d, at, inside);
}

void buildShops(Destruction& d, const char* name, glm::vec3 at, int units, glm::vec3 brick, float front, const RowLook& look) {
    d.site(name, at);
    Kit k{d, at, front, brick};
    constexpr float unit = 5, deep = 8, tall = 3, slab = 0.2f, t = 0.32f, clear = unit - t;
    const glm::vec3 signs[] = {{0.55f, 0.06f, 0.05f}, {0.05f, 0.24f, 0.42f}, {0.70f, 0.42f, 0.04f}, {0.07f, 0.32f, 0.16f}, {0.36f, 0.10f, 0.34f}};
    std::vector<Furniture> inside;
    const Row row(k, units, unit, look);
    auto levels = [&](int i) { return i < 0 || i >= units ? 0 : 2 - (look.less.empty() ? 0 : look.less[static_cast<size_t>(i) % look.less.size()]); };
    auto own = [&](Kit h, int i) { static constexpr float tone[][3] = {{1, 1, 1}, {0.78f, 0.84f, 0.92f}, {1.15f, 1.02f, 0.80f}, {0.92f, 0.70f, 0.66f}, {0.70f, 0.72f, 0.74f}}; h.brick = brick * glm::vec3(tone[i % 5][0], tone[i % 5][1], tone[i % 5][2]); return h; };
    for (int i = 0; i < units; ++i) { Kit h = row.house(i); h.footing({0, 0, 0}, {unit + (look.bend != 0 || i == 0 || i == units - 1 ? 0.8f : 0.0f), 0.5f, deep + 0.8f}, kBase); }
    for (int f = 0; f < 2; ++f) {
        const float y = kBase + (tall + slab) * static_cast<float>(f);
        std::vector<std::array<ObjectId, 4>> wall(static_cast<size_t>(units) + 1);       // the upper row
        for (int r = 0; r < 2; ++r) for (int i = 0; i <= units; ++i) for (int q = 0; q < 4; ++q) if (f < std::max(levels(i - 1), levels(i)))
            wall[i][q] = own(row.wall(i), i).part("Brickwork", {0, y + (static_cast<float>(r) + 0.5f) * tall * 0.5f, (static_cast<float>(q) - 1.5f) * deep * 0.25f}, {t, tall * 0.5f, deep * 0.25f}, M::Brick);
        for (int i = 0; i < units; ++i) if (f < levels(i)) {
            Kit k = own(row.house(i), i);
            constexpr float x = 0;
            const float z = -deep * 0.5f + 0.1f, w = clear * 0.5f;
            for (int r = 0; r < 2; ++r) for (int q = 0; q < 2; ++q)                       // the back wall
                k.part("Brickwork", {x + half(q) * w, y + (static_cast<float>(r) + 0.5f) * tall * 0.5f, deep * 0.5f - 0.1f}, {w, tall * 0.5f, 0.2f}, M::Brick);
            if (f == 0) {                                                                 // a shop window, an open door and the sign above
                k.painted("Shop sign", {x, y + tall - 0.35f, z}, {clear, 0.7f, 0.16f}, M::Wood, signs[(i + units) % 5], 0.10f);
                k.part("Window", {x - half(i % 2) * w * 1.0f, y + (tall - 0.7f) * 0.5f, z}, {w, tall - 0.7f, 0.03f}, M::Glass);
            } else {
                for (int q = 0; q < 2; ++q) k.part("Brickwork", {x + half(q) * w, y + 0.45f, z}, {w, 0.9f, 0.2f}, M::Brick);
                for (int q = 0; q < 2; ++q) k.part("Window", {x + half(q) * w, y + 1.6f, z}, {w, 1.4f, 0.03f}, M::Glass);
                k.part("Lintel", {x, y + tall - 0.35f, z}, {clear, 0.7f, 0.2f}, M::Concrete);
            }
        }
        for (int i = 0; i < units; ++i) for (int q = 0; q < 2; ++q) if (f < levels(i)) {
            Kit k = row.house(i);
            // Stairs at the back of every shop lead to the rooms above it. From there one of them goes on to the roof.
            constexpr float strip = 1.7f;
            constexpr float x = 0;
            const float e = q ? 1.0f : -1.0f;
            const bool open = f == 0 ? q == 1 && levels(i) > 1 : q == 0 && i == units / 2 && units > 4 && !look.roof;
            const float wide = deep * 0.5f - (open ? strip : 0);
            k.add(row.slab(k, {x, y + tall + slab * 0.5f, e * wide * 0.5f}, {unit, slab, wide}));
            if (open && f == 0) for (float w : {-1.0f, 1.0f}) for (int r = 0; r < 2; ++r) {         // the wall is two stacks of bricks here
                const float a = deep * 0.25f * static_cast<float>(r + 1), b = std::max(a - deep * 0.25f, deep * 0.5f - strip);
                if (a - b > 0.05f) addPad(k, wall[i + (w > 0)][q ? 2 + r : 1 - r], {x + w * (unit * 0.5f * row.scale(e * (a + b) * 0.5f) - t * 0.25f), y + tall + slab * 0.5f, e * (a + b) * 0.5f}, {t * 0.5f, slab, a - b});
            }
            if (open) addSteps(k, {x, y, e * (deep * 0.5f - 0.24f - (strip - 0.29f) * 0.5f)}, {clear - 0.12f, strip - 0.29f}, tall + slab, (i + f) % 2 ? 1.0f : -1.0f, 0, {0.52f, 0.40f, 0.28f});
        }
        for (int i = 0; i < units; ++i) if (f < levels(i)) {
            Kit k = row.house(i);
            constexpr float x = 0;
            if (f == 0) inside.push_back({Item::Shelf, k.place({x + 1.4f, y, 0.4f}), true, false, k.turn});
            else inside.push_back({i % 2 ? Item::Sofa : Item::Bed, k.place({x, y, i == units / 2 ? 0.4f : -1.6f}), true, false, k.turn});
        }
    }
    // Above every shop a front of its own shape, and behind it, on some, a roof.
    for (int i = 0; i < units; ++i) {
        Kit h = own(row.house(i), i);
        const float roof = kBase + static_cast<float>(levels(i)) * (tall + slab), z = -deep * 0.5f + 0.12f;
        const int kind = (i * 3 + units + static_cast<int>(look.high * 10)) % 5;
        for (float e : {-1.0f, 1.0f}) h.part("Brickwork", {e * unit * 0.25f, roof + 0.3f, z}, {unit * 0.5f, 0.6f, t}, M::Brick);
        if (kind == 1) h.part("Brickwork", {0, roof + 0.95f, z}, {unit * 0.5f, 0.7f, t}, M::Brick);                             // stepped
        if (kind == 2) h.course("Gable", {0, roof + 1.2f, z}, {unit, 1.2f, t}, {0.0f, t}, M::Wood, signs[(i + 1) % 5], 0.5f);     // pointed
        if (kind == 3) for (int r = 0; r < 3; ++r) { const float a = 0.5236f * static_cast<float>(r), c = 0.5236f * static_cast<float>(r + 1); h.course("Gable", {0, roof + 0.6f + 0.7f * (std::sin(a) + std::sin(c)), z}, {4 * std::cos(a), 1.4f * (std::sin(c) - std::sin(a)), t}, {4 * std::cos(c), t}, M::Wood, signs[(i + 3) % 5], 0.5f); }      // round
        if (look.roof) addRoof(h, static_cast<Roof>(look.roof), {0, roof, 0.4f}, unit, deep - 0.9f, look.high, look.tiles * (i % 2 ? 0.9f : 1.0f), false, 1);
    }
    furnish(d, at, inside);
}

void buildCityHall(Destruction& d, glm::vec3 at, float front) {
    d.site("City hall", at);
    Kit k{d, at, front};
    constexpr float w = 2, L = 16, D = 10, t = 0.32f, row = 1.8f, high = 3 * row, porch = 2.6f, band = 0.6f;
    const float z0 = D * 0.5f - t * 0.5f, zc = -(D * 0.5f + porch - 0.4f);
    k.add(Kit::desc("Foundation", k.place({0, kBase - 0.25f, -porch * 0.5f - 0.2f}), {L + 1.2f, 0.5f, D + porch + 1.2f}, M::Concrete), true);
    for (int r = 0; r < 3; ++r) {
        const float y = kBase + (static_cast<float>(r) + 0.5f) * row;
        for (float side : {-1.0f, 1.0f}) for (int i = 0; i < 8; ++i) {
            if (side < 0 && (i == 3 || i == 4) && r < 2) continue;                        // the great door
            const bool window = r == 1 && i % 2 == 0;
            k.part(window ? "Window" : "Stonework", {(static_cast<float>(i) - 3.5f) * w, y, side * z0}, {w, row, window ? 0.04f : t}, window ? M::Glass : M::Stone);
        }
        for (float side : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i)
{
            const float h = r == 2 ? row - 0.05f : row;      // the roof rests on the front, the middle and the back only
            k.part("Stonework", {side * (L * 0.5f - t * 0.5f), y - (row - h) * 0.5f, (static_cast<float>(i) - 1.5f) * (D - 2 * t) * 0.25f}, {t, h, (D - 2 * t) * 0.25f}, M::Stone);
        }
    }
    // A row of round columns carries the porch, and steel in the middle carries the roof.
    for (int i = 0; i < 8; ++i) {
        ObjectDesc o = Kit::desc("Column", k.place({(static_cast<float>(i) - 3.5f) * 2.2f, kBase + (high - band) * 0.5f, zc}), {0.72f, high - band, 0.72f}, M::Stone);
        o.shape = ShapeKind::Cylinder;
        o.tint = {1.75f, 1.68f, 1.55f};
        k.add(o);
    }
    for (int i = 0; i < 7; ++i) k.part("Architrave", {(static_cast<float>(i) - 3) * 2.2f, kBase + high - band * 0.5f, zc}, {2.2f, band, 0.8f}, M::Stone);
    for (float x : {-7.4f, -4.0f, 0.0f, 4.0f, 7.4f}) k.bar("Column", {x, kBase + (high - 0.36f) * 0.5f, 0}, {0.24f, high - 0.36f, 0.24f}, kGrey);
    for (int i = 0; i < 4; ++i) { const bool end = i == 0 || i == 3; k.bar("Beam", {(i < 2 ? -1.0f : 1.0f) * (end ? 5.7f : 2.0f), kBase + high - 0.18f, 0}, {end ? 3.4f : 4.0f, 0.36f, 0.40f}, kGrey); }
    for (int i = 0; i < 8; ++i) for (int q = 0; q < 2; ++q) k.part("Roof slab", {(static_cast<float>(i) - 3.5f) * w, kBase + high + 0.11f, half(q) * D * 0.5f}, {w, 0.22f, D * 0.5f}, M::Concrete);
    for (int i = 0; i < 8; ++i) k.part("Roof slab", {(static_cast<float>(i) - 3.5f) * w, kBase + high + 0.11f, -D * 0.5f - porch * 0.5f}, {w, 0.22f, porch}, M::Concrete);
    for (float x : {-3.0f, 3.0f}) for (float z : {-2.5f, 2.5f}) k.drum("Column", {x, kBase, z}, 0.34f, 0.30f, high, M::Stone, {0.78f, 0.75f, 0.68f});      // they carry the dome
    k.drum("Drum", {0, kBase + high + 0.22f, 0}, 2.95f, 2.95f, 1.2f, M::Steel, {0.78f, 0.75f, 0.68f}, 0.002f);
    addDome(k, {0, kBase + high + 1.42f, 0}, 2.85f, 3.1f, {0.30f, 0.46f, 0.40f}, 6);
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 4 - r; ++i)                           // a stepped gable above the porch
        k.part("Gable", {(static_cast<float>(i) - static_cast<float>(3 - r) * 0.5f) * 3.8f, kBase + high + 0.22f + (static_cast<float>(r) + 0.5f) * 0.6f, zc + 0.3f}, {3.8f, 0.6f, 0.9f}, M::Stone);
}

void buildClockTower(Destruction& d, glm::vec3 at) {
    d.site("Clock tower", at);
    Kit k{d, at, 1, {0.92f, 0.86f, 0.78f}};
    constexpr float wide = 3.6f, t = 0.36f, row = 1.3f, side = wide - t, off = side * 0.5f, shift = t * 0.5f;
    k.ground({4.8f, 0.6f, 4.8f});
    float y = kBase;
    // Four panels go round like a pinwheel, and every other layer the other way, so the corners interlock.
    auto ring = [&](int r, float h, M m, const char* name) {
        const float s = r % 2 ? -shift : shift;
        for (float e : {1.0f, -1.0f}) {
            if (!(r == 0 && e < 0)) k.part(name, {e * s, y + h * 0.5f, e * off}, {side, h, t}, m);           // the doorway
            k.part(name, {e * off, y + h * 0.5f, -e * s}, {t, h, side}, m);
        }
        y += h;
    };
    ring(1, row, M::Brick, "Brickwork");
    for (int r = 2; r < 9; ++r) ring(r, row, M::Brick, "Brickwork");
    k.part("Cornice", {0, y + 0.15f, 0}, {4.4f, 0.3f, 4.4f}, M::Stone);
    y += 0.3f;
    const float face = y + 1.2f;
    ring(9, 2.4f, M::Stone, "Stonework");
    for (int s = 0; s < 4; ++s) {                                                         // a clock on every side
        const bool alongX = s < 2;
        const float out = s % 2 ? 1.0f : -1.0f;
        auto put = [&](const char* name, float u, float v, float w, float h, float from, float thick, glm::vec3 paint, float light) {
            const float a = out * (wide * 0.5f + from + thick * 0.5f);
            k.painted(name, alongX ? glm::vec3(u, face + v, a) : glm::vec3(a, face + v, u), alongX ? glm::vec3(w, h, thick) : glm::vec3(thick, h, w), M::Plastic, paint, light);
        };
        put("Clock face", 0, 0, 1.8f, 1.8f, 0, 0.06f, {0.86f, 0.84f, 0.76f}, 0.12f);
        put("Clock hand", 0, 0.32f, 0.08f, 0.72f, 0.06f, 0.03f, kDark, 0);
        put("Clock hand", 0.24f, 0, 0.40f, 0.08f, 0.06f, 0.03f, kDark, 0);
    }
    for (auto [w, h, to] : {std::array{4.5f, 0.3f, 4.2f}, {3.4f, 0.5f, 2.3f}, {2.3f, 0.6f, 1.2f}, {1.2f, 0.8f, 0.1f}}) { k.course("Roof", {0, y + h * 0.5f, 0}, {w, h, w}, {to, to}, M::Wood, {0.16f, 0.26f, 0.23f}); y += h; }
}

void buildPetrolStation(Destruction& d, glm::vec3 at, float front, int look) {
    d.site("Petrol station", at);
    Kit k{d, at, front};
    const glm::vec3 red(0.62f, 0.05f, 0.04f), white(0.80f, 0.80f, 0.78f);
    constexpr float high = 4.2f, X = 4.5f, z0 = -4.2f, zw = 2.4f;
    k.ground({15, 0.5f, 15});
    for (float x : {-X, X}) for (float z : {z0 - zw, z0 + zw}) k.bar("Column", {x, kBase + high * 0.5f, z}, {0.26f, high, 0.26f}, white);
    for (float z : {z0 - zw, z0 + zw}) k.bar("Beam", {0, kBase + high - 0.18f, z}, {2 * X - 0.26f, 0.36f, 0.2f}, white);
    for (float x : {-X, X}) k.bar("Beam", {x, kBase + high - 0.18f, z0}, {0.2f, 0.36f, 2 * zw - 0.26f}, white);
    for (int i = 0; i < 4; ++i) for (int q = 0; q < 2; ++q)
        if (look != 1) k.sheet("Canopy", {(static_cast<float>(i) - 1.5f) * 2.7f, kBase + high + 0.22f, z0 + half(q) * 3.3f}, {2.7f, 0.44f, 3.3f}, i % 2 ? white : red);
    if (look == 1) k.drum("Canopy", {0, kBase + high, z0}, 6.3f, 5.6f, 0.7f, M::Steel, red, 0.02f);      // a round one
    if (look == 2) addRoof(k, Roof::Butterfly, {0, kBase + high + 0.44f, z0}, 10.8f, 6.6f, 1.3f, {0.70f, 0.42f, 0.12f}, true, 4);
    for (float x : {-2.2f, 2.2f}) for (float z : {z0 - 1, z0 + 1}) {
        ObjectDesc o = Kit::desc("Petrol pump", k.place({x, kBase + 0.8f, z}), {0.8f, 1.6f, 0.5f}, M::Steel);
        o.fill = 0.08f;
        o.blast = 2.5f;
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = red;
        k.add(o);
        k.painted("Pump display", {x, kBase + 1.85f, z}, {0.8f, 0.5f, 0.4f}, M::Plastic, white, 0.15f);
    }
    // The kiosk.
    constexpr float L = 8, D = 4, zk = 4.4f, row = 1.45f, t = 0.2f;
    for (int r = 0; r < 2; ++r) {
        const float y = kBase + (static_cast<float>(r) + 0.5f) * row;
        for (int i = 0; i < 4; ++i) k.part("Brickwork", {(static_cast<float>(i) - 1.5f) * 2, y, zk + D * 0.5f - t * 0.5f}, {2, row, t}, M::Brick);
        for (float s : {-1.0f, 1.0f}) for (int q = 0; q < 2; ++q) k.part("Brickwork", {s * (L * 0.5f - t * 0.5f), y, zk + half(q) * (D - t) * 0.5f - t * 0.5f}, {t, row, (D - t) * 0.5f}, M::Brick);
    }
    for (int i = 0; i < 3; ++i) k.bar("Column", {(static_cast<float>(i) - 1) * 3.6f, kBase + row, zk - D * 0.5f + 0.4f}, {0.16f, 2 * row, 0.16f}, kGrey);
    for (int i = 0; i < 2; ++i) k.part("Window", {(static_cast<float>(i) - 0.5f) * 3.6f - 0.6f, kBase + row, zk - D * 0.5f + 0.4f}, {2.24f, 2 * row, 0.03f}, M::Glass);
    for (int i = 0; i < 4; ++i) k.part("Roof slab", {(static_cast<float>(i) - 1.5f) * 2.1f, kBase + 2 * row + 0.1f, zk}, {2.1f, 0.2f, D + 0.4f}, M::Concrete);
    if (look) addRoof(k, look == 1 ? Roof::Vault : Roof::Shed, {0, kBase + 2 * row + 0.2f, zk + 0.2f}, 8.4f, D - 0.2f, 1.2f, look == 1 ? glm::vec3(0.10f, 0.30f, 0.42f) : glm::vec3(0.52f, 0.28f, 0.14f), true, 2);
    k.painted("Shop sign", {0, kBase + 2 * row + 0.45f, zk - D * 0.5f}, {6, 0.5f, 0.14f}, M::Wood, red, 0.12f);
}

void buildFootbridge(Destruction& d, glm::vec3 at) {
    d.site("Footbridge", at);
    Kit k{d, at};
    constexpr float out = 5, high = 4.8f, deep = 0.4f, wide = 2;
    constexpr int steps = 16;
    const glm::vec3 paint(0.12f, 0.30f, 0.40f);
    const float deck = kBase + high, rise = (high + 0.16f) / (steps + 1);
    for (float e : {-1.0f, 1.0f}) {
        k.footing({3.2f, 0, e * out}, {9.2f, 0.5f, 1.9f}, kBase);
        for (float x : {-0.8f, 0.8f}) k.bar("Column", {x, kBase + (high - deep) * 0.5f, e * out}, {0.24f, high - deep, 0.24f}, paint);
        // Each step is a pillar of its own.
        for (int i = 0; i < steps; ++i) {
            const float h = rise * static_cast<float>(steps - i);
            k.part("Step", {wide * 0.5f + 0.2f + 0.4f * static_cast<float>(i), kBase + h * 0.5f, e * out}, {0.4f, h, 1.6f}, M::Concrete);
        }
    }
    for (float x : {-0.8f, 0.8f}) k.bar("Beam", {x, deck - deep * 0.5f, 0}, {0.2f, deep, 2 * out + 0.24f}, paint);
    for (int i = 0; i < 6; ++i) {
        const float z = (static_cast<float>(i) - 2.5f) * 1.96f;
        k.part("Deck", {0, deck + 0.08f, z}, {wide, 0.16f, 1.96f}, M::Concrete);
        for (float s : {-1.0f, 1.0f}) if (s < 0 || (i > 0 && i < 5)) k.sheet("Railing", {s * (wide * 0.5f - 0.04f), deck + 0.16f + 0.55f, z}, {0.05f, 1.1f, 1.9f}, paint * 1.5f);
    }
}

void addStreetLight(Destruction& d, glm::vec3 at, glm::vec3 arm) {
    Kit k{d, at};
    k.footing({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 0.14f);
    k.painted("Street light", {0, 3.2f, 0}, {0.14f, 6.12f, 0.14f}, M::Steel, kGrey);
    k.painted("Street light", glm::vec3(0, 6.31f, 0) + arm * 0.73f, glm::vec3(0.10f) + glm::abs(arm) * 1.5f, M::Steel, kGrey, 0, 0.3f);
    k.painted("Lamp", glm::vec3(0, 6.22f, 0) + arm * 1.25f, glm::vec3(0.22f, 0.08f, 0.22f) + glm::abs(arm) * 0.35f, M::Plastic, {1.0f, 0.86f, 0.62f}, 1);
}

void addTrafficLight(Destruction& d, glm::vec3 at, float front) {
    Kit k{d, at, front};
    k.footing({0, 0, 0}, {0.5f, 0.5f, 0.5f}, 0.14f);
    k.painted("Traffic light", {0, 1.6f, 0}, {0.13f, 2.92f, 0.13f}, M::Steel, kGrey);
    k.painted("Traffic light", {0, 3.53f, 0}, {0.36f, 0.94f, 0.26f}, M::Steel, kDark);
    const glm::vec3 lights[] = {{0.05f, 0.75f, 0.22f}, {0.95f, 0.55f, 0.04f}, {0.90f, 0.05f, 0.03f}};
    for (int i = 0; i < 3; ++i) k.painted("Lamp", {0, 3.24f + 0.29f * static_cast<float>(i), -0.15f}, {0.22f, 0.22f, 0.05f}, M::Plastic, lights[i], 0.5f);
}

void addTree(Destruction& d, glm::vec3 at, float size, int kind) {
    Kit k{d, at};
    const glm::vec3 greens[] = {{0.11f, 0.20f, 0.05f}, {0.16f, 0.24f, 0.06f}, {0.07f, 0.16f, 0.06f}};
    const float trunk = 2.0f * size, thick = 0.26f * size;
    k.soil({0, 0, 0}, {0.8f, 0.6f, 0.8f}, 0.02f);
    ObjectDesc t = Kit::desc("Tree trunk", k.place({0, 0.02f + trunk * 0.5f, 0}), {thick, trunk, thick}, M::Wood);
    t.tint = {1.0f, 0.95f, 0.88f};
    t.surface = static_cast<int>(Surface::Bark);
    t.shape = ShapeKind::Cylinder;
    ObjectId below = k.add(t);
    auto crown = [&](glm::vec3 c, glm::vec3 s, int g) {
        ObjectDesc o = Kit::desc("Tree crown", k.place(c), s, M::Wood);
        o.shape = ShapeKind::Rock;
        o.fill = 0.012f;                                     // leaves and air
        o.surface = static_cast<int>(Surface::Leaves);
        o.tint = greens[g % 3];
        const ObjectId id = k.add(o);
        d.join(below, id, grip::Nailed, 1.5f);               // each crown sinks into what is below it
        below = id;
    };
    const float w = 2.7f * size, h = 2.1f * size, y = 0.02f + trunk;
    crown({0, y + h * 0.30f, 0}, {w, h, w}, kind);
    crown({0, y + h * 0.80f, 0}, {w * 0.70f, h * 0.70f, w * 0.70f}, kind + 1);
}

void addBillboard(Destruction& d, glm::vec3 at, float front, glm::vec3 paint) {
    Kit k{d, at, front};
    for (float x : {-2.6f, 2.6f}) {
        k.footing({x, 0, 0}, {1.0f, 0.6f, 1.0f}, 0.14f);
        k.bar("Post", {x, 0.14f + 3.4f, 0}, {0.22f, 6.8f, 0.22f}, kGrey);
    }
    for (int i = 0; i < 2; ++i) for (int q = 0; q < 2; ++q) k.painted("Billboard", {half(i) * 4, 4.2f + 1.5f * half(q) + 0.75f, -0.16f}, {4, 1.5f, 0.10f}, M::Wood, q ? paint : paint * 0.72f);
    k.painted("Billboard", {0, 4.95f, -0.23f}, {5.6f, 0.5f, 0.05f}, M::Plastic, {0.85f, 0.83f, 0.76f}, 0.1f);
}
} // namespace fr
