// The high buildings and the public buildings in the east of the city.
#include "game/blocks.h"
#include "game/city_buildings.h"
#include "game/shapes.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kBase = 0.15f;                               // top of a foundation
constexpr glm::vec3 kDark(0.05f, 0.055f, 0.06f), kGrey(0.30f, 0.32f, 0.34f), kWhite(0.84f, 0.84f, 0.82f), kRed(0.62f, 0.04f, 0.03f);
float f(int i) { return static_cast<float>(i); }
} // namespace

// A lettered board. The letters are drawn on both of its large sides.
ObjectId sign(Kit& k, Sign word, glm::vec3 at, glm::vec3 size, glm::vec3 paint) {
    ObjectDesc o = Kit::desc("Sign", k.place(at), size, M::Plastic);
    o.surface = static_cast<int>(Surface::Lettered);
    o.word = static_cast<int>(word);
    o.tint = paint;
    o.light = 0.25f;
    return k.add(o);
}

// Each level is two storeys high, which keeps the number of parts down. The outer walls hide the frame completely.
using Floors = std::vector<std::vector<Furniture>>;           // the furniture of a tower, a few floors in each list
float addTower(Destruction& d, const TowerSpec& s, glm::vec3 at, Floors& inside) {
    Kit k{d, at};
    constexpr float slab = 0.25f, deep = 0.55f, wide = 0.30f, skin = 0.12f, gap = 0.05f;
    const float tall = s.level - slab, bay = s.bay;
    const float X0 = -f(s.nx) * bay * 0.5f, Z0 = -f(s.nz) * bay * 0.5f;
    // The bays that are still there on a level: a tower steps back as it rises.
    struct Plan { int i0, i1, j0, j1; };
    auto plan = [&](int l) {
        int back = 0;
        for (int step : s.steps) back += l >= step;
        return Plan{back, s.nx - back, back, s.nz - back};
    };
    // A column is as thick as what stands on it asks for.
    auto thickness = [&](int l, int i, int j) {
        float bays = 0;
        for (int u = l; u < s.levels; ++u) {
            const Plan p = plan(u);
            for (int a : {i - 1, i}) for (int b : {j - 1, j}) bays += 0.25f * f(a >= p.i0 && a < p.i1 && b >= p.j0 && b < p.j1);
        }
        return std::clamp(0.30f + s.heavy * std::sqrt(bays * bay * bay) * 0.036f, 0.40f, 2.0f);
    };
    // Where the tower steps back, its new outer columns stand right on the inner ones below, so the floor reaches past them.
    auto edge = [&](int l) {
        float out = 0;
        for (int step : s.steps) if (l >= step) out = 0.5f * thickness(step, plan(step).i0, plan(step).j0 + 1);
        return out;
    };
    k.ground({f(s.nx) * bay + 1.6f, 0.6f, f(s.nz) * bay + 1.6f});
    for (int l = 0; l < s.levels; ++l) {
        const Plan p = plan(l), above = plan(std::min(l + 1, s.levels - 1));
        const float y = kBase + s.level * f(l), top = y + tall;
        const float e = edge(l), x0 = X0 + f(p.i0) * bay - e, x1 = X0 + f(p.i1) * bay + e, z0 = Z0 + f(p.j0) * bay - e, z1 = Z0 + f(p.j1) * bay + e;
        const bool covered = l > 0 && s.style != Tower::Bare;
        auto hide = [&](ObjectDesc o) { o.inside = covered; return k.add(o); };
        // Outer columns stand with their outer face on the edge of the floor.
        auto spot = [&](int i, int j) {
            const float t = thickness(l, i, j) * 0.5f;
            return glm::vec2(std::clamp(X0 + f(i) * bay, x0 + t, x1 - t), std::clamp(Z0 + f(j) * bay, z0 + t, z1 - t));
        };
        for (int i = p.i0; i <= p.i1; ++i) for (int j = p.j0; j <= p.j1; ++j) {
            const float t = thickness(l, i, j);
            const glm::vec2 c = spot(i, j);
            hide(Kit::desc("Column", k.place({c.x, y + tall * 0.5f, c.y}), {t, tall, t}, M::Concrete));
        }
        auto beam = [&](int i, int j, bool alongX) {
            const glm::vec2 a = spot(i, j), b = alongX ? spot(i + 1, j) : spot(i, j + 1);
            const float ta = thickness(l, i, j) * 0.5f, tb = (alongX ? thickness(l, i + 1, j) : thickness(l, i, j + 1)) * 0.5f;
            const float from = (alongX ? a.x : a.y) + ta, to = (alongX ? b.x : b.y) - tb;
            // It has to meet the faces of both columns, and stay inside the edge of the floor.
            float side = alongX ? (a.y + b.y) * 0.5f : (a.x + b.x) * 0.5f;
            ObjectDesc o = Kit::desc("Beam", k.place(alongX ? glm::vec3((from + to) * 0.5f, top - deep * 0.5f, side) : glm::vec3(side, top - deep * 0.5f, (from + to) * 0.5f)),
                                     alongX ? glm::vec3(to - from, deep, wide) : glm::vec3(wide, deep, to - from), M::Steel);
            o.fill = 0.25f;
            o.profile = true;
            o.surface = static_cast<int>(Surface::PaintedSmooth);
            o.tint = kGrey;
            hide(o);
        };
        for (int i = p.i0; i < p.i1; ++i) for (int j = p.j0; j <= p.j1; ++j) beam(i, j, true);
        for (int i = p.i0; i <= p.i1; ++i) for (int j = p.j0; j < p.j1; ++j) beam(i, j, false);
        for (int i = p.i0; i < p.i1; ++i) for (int j = p.j0; j < p.j1; ++j) {
            const float a0 = i == p.i0 ? x0 : X0 + f(i) * bay, a1 = i == p.i1 - 1 ? x1 : X0 + f(i + 1) * bay, b0 = j == p.j0 ? z0 : Z0 + f(j) * bay, b1 = j == p.j1 - 1 ? z1 : Z0 + f(j + 1) * bay;
            ObjectDesc o = Kit::desc("Floor", k.place({(a0 + a1) * 0.5f, top + slab * 0.5f, (b0 + b1) * 0.5f}), {a1 - a0, slab, b1 - b0}, M::Concrete);
            o.fill = 0.6f;                                   // hollow slabs
            o.inside = covered && l + 1 < s.levels && i >= above.i0 && i < above.i1 && j >= above.j0 && j < above.j1;
            k.add(o);
        }
        addLift(k, {bay * 0.5f, y, bay * 0.5f}, covered);
        if (s.style == Tower::Bare) continue;
        // Rooms: thin walls, lower than the beams, and in every bay what belongs there.
        if (l > 0) addRooms(k, p.i1 - p.i0, p.j1 - p.j0, {X0 + f(p.i0) * bay, Z0 + f(p.j0) * bay}, bay, y, 3.0f, l, 1, [&](int i, int j, bool alongX) {
            i += p.i0, j += p.j0;
            const glm::vec2 a = spot(i, j), b = alongX ? spot(i + 1, j) : spot(i, j + 1);
            const float from = (alongX ? a.x : a.y) + thickness(l, i, j) * 0.5f, to = (alongX ? b.x : b.y) - (alongX ? thickness(l, i + 1, j) : thickness(l, i, j + 1)) * 0.5f;
            return Span{(from + to) * 0.5f, to - from};
        });
        if (l % 4 == 0) inside.emplace_back();
        for (int i = p.i0; i < p.i1; ++i) for (int j = p.j0; j < p.j1; ++j) {
            const glm::vec3 mid(X0 + (f(i) + 0.5f) * bay, y, Z0 + (f(j) + 0.5f) * bay);
            const float corner = bay * 0.5f - thickness(l, i + 1, j + 1) * 0.5f - 0.6f;
            if (i == s.nx / 2 && j == s.nz / 2) { inside.back().push_back({Item::Plant, k.place(mid + glm::vec3(-corner, 0, corner)), true}); continue; }       // the lift is here
            const int v = i * 3 + j * 5 + l * 7;
            constexpr Room offices[] = {Room::Office, Room::Office, Room::Meeting, Room::Office, Room::Lounge, Room::Archive, Room::Office};
            if (l > 0) furnishBay(inside.back(), k, mid, bay - 2 * std::max(0.0f, thickness(l, p.i0, p.j0) - 0.75f), s.beds ? (v % 6 == 4 ? Room::Lounge : Room::Bedroom) : offices[v % 7], v);
            else if (i == (p.i0 + p.i1) / 2 && j == 0) inside.back().push_back({Item::Counter, k.place(mid + glm::vec3(-bay * 0.5f + 1.9f, 0, 0.4f)), false});         // beside the way in
            else if ((i + j) % 2 == 0) furnishBay(inside.back(), k, mid, bay, Room::Lobby, 0);
        }
        for (int side = 0; side < 4; ++side) {
            const bool alongX = side < 2;
            const float out = side % 2 ? 1.0f : -1.0f;
            for (int i = alongX ? p.i0 : p.j0; i < (alongX ? p.i1 : p.j1); ++i) {
                const float mid = (alongX ? X0 : Z0) + (f(i) + 0.5f) * bay, face = (side % 2 ? (alongX ? z1 : x1) : (alongX ? z0 : x0)) + out * skin * 0.5f;
                auto put = [&](ObjectDesc o, float t, float h, float w, float high, float thick) {
                    o.at.pos = k.place(alongX ? glm::vec3(mid + t, y + h, face) : glm::vec3(face, y + h, mid + t));
                    o.size = alongX ? glm::vec3(w, high, thick) : glm::vec3(thick, high, w);
                    k.add(o);
                };
                // The corners are closed by the walls along x.
                const bool lo = i == (alongX ? p.i0 : p.j0), hi = i == (alongX ? p.i1 : p.j1) - 1;
                const float over = e + (alongX ? skin : 0), more = over * f(lo + hi), shift = over * 0.5f * f(hi - lo);
                if (l == 0) {                                // a lobby behind real glass; the way in stays open
                    if (side == 0 && i == (p.i0 + p.i1) / 2) continue;
                    for (int q = 0; q < 2; ++q) put(Kit::desc("Window", {}, {}, M::Glass), (f(q) - 0.5f) * bay * 0.5f, tall * 0.5f, bay * 0.5f - 0.02f, tall, 0.04f);
                    continue;
                }
                ObjectDesc o = Kit::desc("Facade", {}, {}, s.style == Tower::Glass ? M::Glass : M::Concrete);
                o.surface = static_cast<int>(s.style == Tower::Glass ? Surface::Curtain : Surface::Punched);
                o.tint = s.paint;
                o.fill = s.style == Tower::Glass ? 0.20f : 0.25f;
                o.light = 0.10f;
                const float under = std::count(s.steps.begin(), s.steps.end(), l) ? 0 : slab;       // on a step it stands on the roof below
                put(o, shift, (s.level - gap - slab - under) * 0.5f, bay + more, s.level - gap - slab + under, skin);
            }
        }
    }
    addLift(k, {bay * 0.5f, kBase + s.level * f(s.levels), bay * 0.5f}, false);
    return kBase + s.level * f(s.levels);
}

void buildTower(Destruction& d, const TowerSpec& s, glm::vec3 at) {
    const int tower = d.site(s.name, at);
    Floors inside;
    const float top = addTower(d, s, at, inside);
    Kit k{d, at};
    if (s.mast > 0) {                                        // a steel mast on the roof
        k.painted("Mast foot", {0, top + 0.6f, 0}, {3.0f, 1.2f, 3.0f}, M::Concrete, glm::vec3(0.6f));
        const float part = s.mast / 4;
        for (int i = 0; i < 4; ++i) {
            const float t = 0.9f - 0.2f * f(i);
            k.painted("Mast", {0, top + 1.2f + (f(i) + 0.5f) * part, 0}, {t, part, t}, M::Steel, i % 2 ? kRed : kWhite, 0, 0.12f);
        }
        k.painted("Lamp", {0, top + 1.2f + s.mast + 0.2f, 0}, {0.4f, 0.4f, 0.4f}, M::Plastic, {0.95f, 0.05f, 0.03f}, 1);
    } else {
        k.sheet("Roof unit", {-s.bay * 0.4f, top + 1.0f, s.bay * 0.3f}, {3.6f, 2.0f, 3.0f}, {0.50f, 0.52f, 0.53f});
        k.sheet("Roof unit", {s.bay * 0.45f, top + 0.7f, -s.bay * 0.3f}, {2.4f, 1.4f, 3.4f}, {0.42f, 0.45f, 0.47f});
    }
    for (const auto& list : inside) furnishTower(d, at, tower, list);
}

// Two towers in one building: a bridge high up ties them together.
void buildTwinTowers(Destruction& d, const TwinSpec& s, glm::vec3 at, float apart, int bridge) {
    const int both = d.site(s.name, at);
    Floors inside;
    const float half = s.outer * std::cos(3.14159265f / f(s.sides));      // a flat side looks at the other tower
    for (float e : {-1.0f, 1.0f}) addShape(d, ShapeSpec{.name = s.name, .plan = ringShape(s.sides, s.inner, s.outer), .levels = s.levels, .level = s.level, .skin = Skin::Glass, .paint = s.paint, .top = e < 0 ? Top::Dome : Top::Cone}, at + glm::vec3(e * apart * 0.5f, 0, 0), inside);
    Kit k{d, at};
    // It hangs between the facades, on steel that reaches the columns through a gap in them.
    const float y = kBase + s.level * f(bridge), clear = apart - 2 * half - 0.24f;
    for (float z : {-1.4f, 1.4f}) k.bar("Bridge beam", {0, y + 0.3f, z}, {clear, 0.6f, 0.3f}, kWhite);
    for (int i = 0; i < 3; ++i) {
        const float x = (f(i) - 1) * clear / 3, w = clear / 3;
        k.painted("Bridge floor", {x, y + 0.68f, 0}, {w - 0.10f, 0.16f, 3.2f}, M::Concrete, glm::vec3(0.75f), 0, 0.6f);
        for (float z : {-1.57f, 1.57f}) k.part("Window", {x, y + 2.01f, z}, {w - 0.10f, 2.5f, 0.05f}, M::Glass);
        k.sheet("Bridge roof", {x, y + 3.31f, 0}, {w - 0.10f, 0.10f, 3.4f}, kWhite);
    }
    for (const auto& list : inside) furnishTower(d, at, both, list);
}

// Columns, beams and floors as in the office blocks, but with wide bays and walls that can be brick, plaster or glass.
float addBlock(Kit& k, const Block& b, int door, std::vector<Furniture>* inside, Item main) {
    constexpr float slab = 0.2f, deep = 0.40f, col = 0.48f, low = 0.95f, thick = 0.16f;
    const float wide = b.there ? 0.32f : 0.22f;              // walls stand on some of these
    const float tall = b.storey - slab, room = tall - deep, L = f(b.nx) * b.bay, D = f(b.nz) * b.bay;
    auto on = [&](int i, int j, int s) { return i >= 0 && j >= 0 && i < b.nx && j < b.nz && s >= 0 && s < b.storeys && (!b.there || b.there(i, j, s)); };
    auto X = [&](int i) { return f(i) * b.bay - L * 0.5f; };
    auto Z = [&](int i) { return f(i) * b.bay - D * 0.5f; };
    if (!b.there) k.add(Kit::desc("Foundation", k.place({0, kBase - 0.25f, 0}), {L + 1, 0.5f, D + 1}, M::Concrete), true);
    else for (int i = 0; i < b.nx; ++i) for (int j = 0; j < b.nz; ++j) if (on(i, j, 0)) k.add(Kit::desc("Foundation", k.place({X(i) + b.bay * 0.5f, kBase - 0.25f, Z(j) + b.bay * 0.5f}), {b.bay + 1, 0.5f, b.bay + 1}, M::Concrete), true);
    for (int s = 0; s < b.storeys; ++s) {
        const float y = kBase + b.storey * f(s), top = y + tall, clear = b.bay - col;
        const int deepIn = s >= b.mirrored ? 1 : 2;
        const bool climb = b.nx > 1 && b.nz > 1;
        const int stairs = s % 2;                            // they change bays from floor to floor, always along the back
        Column own[2];
        for (int i = 0; i <= b.nx; ++i) for (int j = 0; j <= b.nz; ++j) {
            if (!on(i - 1, j - 1, s) && !on(i, j - 1, s) && !on(i - 1, j, s) && !on(i, j, s)) continue;
            ObjectDesc o = Kit::desc("Column", k.place({X(i), y + tall * 0.5f, Z(j)}), {col, tall, col}, M::Concrete);
            o.surface = static_cast<int>(Surface::PaintedSmooth);
            o.tint = b.pillar;
            if (on(i - 1, j - 1, s) && on(i, j - 1, s) && on(i - 1, j, s) && on(i, j, s)) o.inside = deepIn;
            const ObjectId id = k.add(o);
            if (j == b.nz && (i == stairs || i == stairs + 1)) own[i - stairs] = {id, col, i == 0 || i == b.nx};
        }
        for (int i = 0; i < b.nx; ++i) for (int j = 0; j <= b.nz; ++j) if (on(i, j - 1, s) || on(i, j, s)) k.bar("Beam", {X(i) + b.bay * 0.5f, top - deep * 0.5f, Z(j)}, {clear, deep, wide}, b.frame, on(i, j - 1, s) && on(i, j, s) ? deepIn : 0);
        for (int i = 0; i <= b.nx; ++i) for (int j = 0; j < b.nz; ++j) if (on(i - 1, j, s) || on(i, j, s)) k.bar("Beam", {X(i), top - deep * 0.5f, Z(j) + b.bay * 0.5f}, {wide, deep, clear}, b.frame, on(i - 1, j, s) && on(i, j, s) ? deepIn : 0);
        if (climb) {
            addStairBay(k, {X(stairs) + b.bay * 0.5f, y, Z(b.nz - 1) + b.bay * 0.5f}, b.bay, tall, slab, col * 0.5f + 0.06f, stairs ? -1.0f : 1.0f, deepIn, own[0], own[1]);
            addRooms(k, b.nx, b.nz, {X(0), Z(0)}, b.bay, y, room, s, deepIn, [&](int i, int j, bool alongX) { return Span{(alongX ? X(i) : Z(j)) + b.bay * 0.5f, on(i, j, s) && (alongX ? on(i, j - 1, s) : on(i - 1, j, s)) ? clear : 0}; });
            if (inside) officeFloor(*inside, k, b.nx, b.nz, {X(0), Z(0)}, b.bay, y, s, main, [&](int i, int j) { return on(i, j, s); });
        }
        for (int i = 0; i < b.nx; ++i) for (int j = 0; j < b.nz; ++j) if (on(i, j, s) && (!climb || i != stairs || j != b.nz - 1)) k.d.joinTouching(k.d.part(k.turned(Kit::desc("Floor", k.place({X(i) + b.bay * 0.5f, top + slab * 0.5f, Z(j) + b.bay * 0.5f}), {b.bay, slab, b.bay}, M::Concrete)), false), true, b.storeys > 4 ? &grip::Cleats : nullptr);
        bool entered = s > 0;
        for (int side = 0; side < 4; ++side) for (int i = 0; i < (side < 2 ? b.nx : b.nz); ++i) for (int row = 0; row < (side < 2 ? b.nz : b.nx); ++row) {
            const bool alongX = side < 2;
            const int out = side % 2 ? 1 : -1;
            if (!(alongX ? on(i, row, s) && !on(i, row + out, s) : on(row, i, s) && !on(row + out, i, s))) continue;
            if (side == 0 && i == door && !entered) { entered = true; continue; }
            const float across = (alongX ? Z(row + side % 2) : X(row + side % 2)) - f(out) * thick * 0.5f, mid = (alongX ? X(i) : Z(i)) + b.bay * 0.5f;
            auto spot = [&](float t, float h) { return alongX ? glm::vec3(mid + t, y + h, across) : glm::vec3(across, y + h, mid + t); };
            auto size = [&](float w, float h, float t) { return alongX ? glm::vec3(w, h, t) : glm::vec3(t, h, w); };
            if (b.brick) for (int q = 0; q < 2; ++q) k.part("Brickwork", spot((f(q) - 0.5f) * clear * 0.5f, low * 0.5f), size(clear * 0.5f, low, thick), M::Brick);
            else k.painted("Panel", spot(0, low * 0.5f), size(clear - 0.09f, low, thick), M::Concrete, b.wall, 0, 0.6f);
            const float slack = b.there && side == 0 ? 0.07f : 0.0f;       // walls of a higher storey may stand on this beam: it must not lean on the glass
            for (int q = 0; q < 2; ++q) {
                ObjectDesc o = Kit::desc("Window", k.place(spot((f(q) - 0.5f) * clear * 0.5f, low + (room - low - slack) * 0.5f)), size(clear * 0.5f, room - low - slack, 0.03f), M::Glass);
                if (s >= b.mirrored) { o.surface = static_cast<int>(Surface::PaintedSmooth); o.tint = {0.10f, 0.15f, 0.19f}; }
                k.add(o);
            }
        }
    }
    return kBase + b.storey * f(b.storeys);
}
void parapet(Kit& k, const Block& b, float h, glm::vec3 paint) {
    const float L = f(b.nx) * b.bay, D = f(b.nz) * b.bay;
    auto on = [&](int i, int j, int s) { return i >= 0 && j >= 0 && i < b.nx && j < b.nz && s < b.storeys && (!b.there || b.there(i, j, s)); };
    for (int s = 0; s < b.storeys; ++s) for (int i = 0; i < b.nx; ++i) for (int j = 0; j < b.nz; ++j) if (on(i, j, s) && !on(i, j, s + 1)) {
        const glm::vec3 m((f(i) + 0.5f) * b.bay - L * 0.5f, kBase + b.storey * f(s + 1) + h * 0.5f, (f(j) + 0.5f) * b.bay - D * 0.5f);
        for (int e : {-1, 1}) {
            if (!on(i, j + e, s)) k.painted("Parapet", m + glm::vec3(0, 0, f(e) * (b.bay * 0.5f - 0.1f)), {b.bay - 0.42f, h, 0.2f}, M::Concrete, paint);
            if (!on(i + e, j, s)) k.painted("Parapet", m + glm::vec3(f(e) * (b.bay * 0.5f - 0.1f), 0, 0), {0.2f, h, b.bay}, M::Concrete, paint);
        }
    }
}
// A parapet round a flat roof.
void parapet(Kit& k, float L, float D, float y, float h, glm::vec3 paint, float piece) {
    const int nx = std::max(1, static_cast<int>(std::lround(L / piece))), nz = std::max(1, static_cast<int>(std::lround((D - 0.4f) / piece)));
    for (float e : {-1.0f, 1.0f}) {
        for (int i = 0; i < nx; ++i) k.painted("Parapet", {((f(i) + 0.5f) / f(nx) - 0.5f) * L, y + h * 0.5f, e * (D * 0.5f - 0.1f)}, {L / f(nx), h, 0.2f}, M::Concrete, paint);
        for (int i = 0; i < nz; ++i) k.painted("Parapet", {e * (L * 0.5f - 0.1f), y + h * 0.5f, ((f(i) + 0.5f) / f(nz) - 0.5f) * (D - 0.4f)}, {0.2f, h, (D - 0.4f) / f(nz)}, M::Concrete, paint);
    }
}
// A roof on posts in front of a door.
void canopy(Kit& k, glm::vec3 at, float L, float D, float high, glm::vec3 paint) {
    k.footing({at.x, 0, at.z}, {L, 0.5f, D}, kBase);
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.bar("Column", {at.x + x * (L * 0.5f - 0.3f), kBase + high * 0.5f, at.z + z * (D * 0.5f - 0.3f)}, {0.22f, high, 0.22f}, kGrey);
    for (float z : {-1.0f, 1.0f}) k.bar("Beam", {at.x, kBase + high - 0.17f, at.z + z * (D * 0.5f - 0.3f)}, {L - 0.82f, 0.34f, 0.2f}, kGrey);
    for (float x : {-1.0f, 1.0f}) k.painted("Canopy", {at.x + x * L * 0.25f, kBase + high + 0.12f, at.z}, {L * 0.5f, 0.24f, D}, M::Concrete, paint, 0, 0.5f);
}

void buildHospital(Destruction& d, glm::vec3 at, float front) {
    d.site("Hospital", at);
    Kit k{d, at, front};
    const Block b{5, 3, 5, 6, 3.4f, glm::vec3(1.02f), kGrey, glm::vec3(1.02f), false, 1, [](int i, int j, int s) { return j == 2 || (i == 0 && s < 4) || (i == 4 && s < 3); }};      // a U round a court, its wings of different height
    std::vector<Furniture> inside;
    const float top = addBlock(k, b, 2, &inside, Item::Bed), back = 6, zb = 3;
    parapet(k, b, 0.8f, kWhite);
    // A helicopter pad on the roof: a round slab with an H, on a thick stump.
    k.part("Column", {9, top + 0.5f, back}, {1.6f, 1.0f, 1.6f}, M::Concrete);
    ObjectDesc pad = Kit::desc("Helipad", k.place({9, top + 1.12f, back}), {9, 0.24f, 9}, M::Concrete);
    pad.shape = ShapeKind::Cylinder;
    pad.tint = {0.50f, 0.52f, 0.54f};
    pad.fill = 0.3f;
    k.add(pad);
    for (float x : {-1.0f, 1.0f}) k.painted("Pad mark", {9 + x * 1.2f, top + 1.255f, back}, {0.5f, 0.03f, 4}, M::Plastic, kWhite);
    k.painted("Pad mark", {9, top + 1.255f, back}, {1.9f, 0.03f, 0.5f}, M::Plastic, kWhite);
    // The red cross stands on the roof, the name is above the door.
    const float zf = zb - 0.10f;
    k.part("Stand", {-9, top + 0.5f, back}, {1.2f, 1.0f, 1.2f}, M::Concrete);
    k.painted("Red cross", {-9, top + 3.0f, back}, {1.2f, 4.0f, 0.5f}, M::Plastic, {0.80f, 0.02f, 0.02f}, 0.5f, 0.3f);
    for (float x : {-1.0f, 1.0f}) k.painted("Red cross", {-9 + x * 1.3f, top + 3.0f, back}, {1.4f, 1.2f, 0.5f}, M::Plastic, {0.80f, 0.02f, 0.02f}, 0.5f, 0.3f);
    sign(k, Sign::Hospital, {0, kBase + 2 * 3.4f + 0.30f, zf}, {12, 1.4f, 0.2f}, {0.05f, 0.20f, 0.42f});
    canopy(k, {0, 0, zb - 3.2f}, 7, 4.4f, 3.0f, kWhite);
    furnish(d, at, inside);
}

void buildSchool(Destruction& d, glm::vec3 at, float front) {
    d.site("School", at);
    Kit k{d, at, front, {1.05f, 0.80f, 0.62f}};
    const Block b{6, 2, 2, 5.5f, 3.4f, kWhite, kGrey, {0.86f, 0.80f, 0.70f}, true, 1, [](int i, int j, int s) { return s == 0 ? i < 5 || j == 1 : i < 4; }};
    std::vector<Furniture> inside;
    const float top = addBlock(k, b, 3, &inside, Item::Table), L = 33, D = 11;
    parapet(k, b, 0.6f, {0.78f, 0.74f, 0.66f});
    addRoof(k, Roof::Hip, {-5.5f, top, 0}, 21.0f, D - 0.6f, 2.6f, {0.34f, 0.14f, 0.09f}, false, 4);
    sign(k, Sign::School, {2.75f, kBase + 3.4f - 0.30f, -D * 0.5f - 0.10f}, {6, 1.0f, 0.2f}, {0.30f, 0.10f, 0.05f});
    // A bell turret on the lower roof.
    const float low = kBase + 3.4f;
    for (float x : {-0.8f, 0.8f}) for (float z : {-0.8f, 0.8f}) k.part("Post", {8.25f + x, low + 1.4f, z}, {0.24f, 2.8f, 0.24f}, M::Wood);
    k.course("Turret roof", {8.25f, low + 2.95f, 0}, {2.6f, 0.3f, 2.6f}, {1.6f, 1.6f}, M::Wood, {0.16f, 0.26f, 0.23f});
    k.course("Turret roof", {8.25f, low + 3.7f, 0}, {1.6f, 1.2f, 1.6f}, {0.1f, 0.1f}, M::Wood, {0.16f, 0.26f, 0.23f});
    // The gym next to it: brick piers carry steel beams and a sheet roof.
    constexpr float W = 10, G = 14, high = 5.2f, t = 0.4f;
    const float gx = -L * 0.5f + W * 0.5f, gz = D * 0.5f + 1.2f + G * 0.5f;
    k.footing({gx, 0, gz}, {W + 0.8f, 0.5f, G + 0.8f}, kBase);
    for (float e : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i) for (int r = 0; r < 4; ++r) {
        const bool window = r == 2;
        k.part(window ? "Window" : "Brickwork", {gx + e * (W - t) * 0.5f, kBase + (f(r) + 0.5f) * high / 4, gz + (f(i) - 1.5f) * G / 4}, {window ? 0.04f : t, high / 4, G / 4 - (window ? 0.8f : 0)}, window ? M::Glass : M::Brick);
        if (window) k.part("Brickwork", {gx + e * (W - t) * 0.5f, kBase + (f(r) + 0.5f) * high / 4, gz + (f(i) - 2.0f) * G / 4 + 0.2f}, {t, high / 4, 0.4f}, M::Brick);
        if (window) k.part("Brickwork", {gx + e * (W - t) * 0.5f, kBase + (f(r) + 0.5f) * high / 4, gz + (f(i) - 1.0f) * G / 4 - 0.2f}, {t, high / 4, 0.4f}, M::Brick);
    }
    for (int r = 0; r < 4; ++r) for (int i = 0; i < 3; ++i) if (i != 1 || r > 1) k.part("Brickwork", {gx + (f(i) - 1) * (W - 2 * t) / 3, kBase + (f(r) + 0.5f) * high / 4, gz + (G - t) * 0.5f}, {(W - 2 * t) / 3, high / 4, t}, M::Brick);
    for (int i = 0; i < 5; ++i) k.bar("Rafter", {gx, kBase + high + 0.2f, gz + (f(i) - 2) * (G - 0.4f) / 4}, {W, 0.4f, 0.24f}, kGrey);
    { Kit g = k.at({gx, 0, gz}, 1.5707963f); addRoof(g, Roof::Vault, {0, kBase + high + 0.40f, 0}, G - 0.4f, W, 2.0f, {0.40f, 0.46f, 0.44f}, true, 3); }      // the gym under a round roof
    furnish(d, at, inside);
}

void buildPoliceStation(Destruction& d, glm::vec3 at, float front) {
    d.site("Police station", at);
    Kit k{d, at, front};
    const glm::vec3 blue(0.05f, 0.13f, 0.34f);
    std::vector<Furniture> inside;
    const Block b{3, 2, 3, 5, 3.3f, blue, kGrey, glm::vec3(0.95f), false, 1, [](int i, int j, int s) { return s == 0 || (s == 1 ? i < 2 || j == 1 : i < 2 && j == 1); }};      // in steps
    const float top = addBlock(k, b, 1, &inside), D = 10;
    parapet(k, b, 0.7f, kWhite);
    addRoof(k, Roof::Shed, {-2.5f, top, 2.5f}, 9.4f, 4.4f, 1.3f, blue, true, 2);
    sign(k, Sign::Police, {0, kBase + 3.3f - 0.30f, -D * 0.5f - 0.10f}, {6, 1.0f, 0.2f}, blue);
    for (float x : {-3.6f, 3.6f}) k.painted("Lamp", {x, kBase + 3.3f - 0.3f, -D * 0.5f - 0.17f}, {0.5f, 0.6f, 0.34f}, M::Plastic, {0.08f, 0.25f, 0.95f}, 1);
    k.bar("Radio mast", {5.6f, kBase + 6.6f + 3.5f, 2}, {0.3f, 7, 0.3f}, kRed);
    k.sheet("Roof unit", {-2.5f, kBase + 6.6f + 0.7f, -2.4f}, {2.6f, 1.4f, 2.6f}, {0.50f, 0.52f, 0.53f});
    furnish(d, at, inside);
}

void buildFireStation(Destruction& d, glm::vec3 at, float front) {
    d.site("Fire station", at);
    Kit k{d, at, front, {1.10f, 0.70f, 0.62f}};
    constexpr float bay = 5, D = 11, tall = 4.4f, slab = 0.28f, t = 0.36f;
    constexpr int n = 3;
    const float L = bay * n;
    k.ground({L + 1, 0.5f, D + 1});
    // Brick walls between the engines carry the floor of the crew rooms above.
    for (int s = 0; s < 2; ++s) {
        const float h = s ? 3.0f : tall, y = kBase + (s ? tall + slab : 0);
        const int rows = s ? 2 : 3;
        for (int i = 0; i <= n; ++i) for (int r = 0; r < rows; ++r) for (int q = 0; q < 4; ++q)
            k.part("Brickwork", {(f(i) - n * 0.5f) * bay, y + (f(r) + 0.5f) * h / f(rows), (f(q) - 1.5f) * D * 0.25f}, {t, h / f(rows), D * 0.25f}, M::Brick);
        for (int i = 0; i < n; ++i) {
            const float x = (f(i) + 0.5f - n * 0.5f) * bay, clear = bay - t;
            for (int r = 0; r < rows; ++r) for (int q = 0; q < 2; ++q) k.part("Brickwork", {x + (f(q) - 0.5f) * clear * 0.5f, y + (f(r) + 0.5f) * h / f(rows), D * 0.5f - 0.12f}, {clear * 0.5f, h / f(rows), 0.24f}, M::Brick);
            const float z = -D * 0.5f + 0.12f;
            if (s) {
                for (int q = 0; q < 2; ++q) { k.part("Brickwork", {x + (f(q) - 0.5f) * clear * 0.5f, y + 0.5f, z}, {clear * 0.5f, 1, 0.24f}, M::Brick); k.part("Window", {x + (f(q) - 0.5f) * clear * 0.5f, y + 1.75f, z}, {clear * 0.5f, 1.5f, 0.04f}, M::Glass); }
                k.part("Lintel", {x, y + 2.75f, z}, {clear, 0.5f, 0.24f}, M::Concrete);
            } else {
                k.part("Lintel", {x, y + h - 0.3f, z}, {clear, 0.6f, 0.24f}, M::Concrete);
                if (i != 1) for (int r = 0; r < 3; ++r) k.sheet("Door", {x, y + (f(r) + 0.5f) * (h - 0.6f) / 3, z}, {clear, (h - 0.6f) / 3, 0.08f}, kRed);
            }
            for (int q = 0; q < 2; ++q) k.painted("Floor", {x, y + h + slab * 0.5f, (f(q) - 0.5f) * D * 0.5f}, {bay, slab, D * 0.5f}, M::Concrete, glm::vec3(0.75f), 0, 0.5f);
        }
    }
    sign(k, Sign::Fire, {0, kBase + tall - 0.3f, -D * 0.5f - 0.11f}, {5, 0.9f, 0.2f}, kRed);
    // The tower where the hoses dry.
    const float x = L * 0.5f + 2.2f, side = 2.6f, off = side * 0.5f, shift = 0.14f;
    k.footing({x, 0, 2}, {3.8f, 0.6f, 3.8f}, kBase);
    for (int r = 0; r < 10; ++r) {
        const float y = kBase + (f(r) + 0.5f) * 1.2f, s = r % 2 ? -shift : shift;
        for (float e : {1.0f, -1.0f}) { k.part("Brickwork", {x + e * s, y, 2 + e * off}, {side, 1.2f, 0.28f}, M::Brick); k.part("Brickwork", {x + e * off, y, 2 - e * s}, {0.28f, 1.2f, side}, M::Brick); }
    }
    k.painted("Roof", {x, kBase + 12.15f, 2}, {3.4f, 0.3f, 3.4f}, M::Wood, kRed);
    addRoof(k, Roof::Pyramid, {x, kBase + 12.3f, 2}, 3.4f, 3.4f, 3.2f, kRed, false, 1);
    addRoof(k, Roof::Gable, {0, kBase + tall + 2 * slab + 3.0f, 0}, L + 0.4f, D + 0.5f, 3.2f, {0.20f, 0.21f, 0.23f}, false, 3);
}

void buildMall(Destruction& d, glm::vec3 at, float front) {
    d.site("Shopping mall", at);
    Kit k{d, at, front};
    const float top = addBlock(k, {6, 3, 2, 6, 4.2f, {0.66f, 0.62f, 0.55f}, {0.50f, 0.16f, 0.05f}, {0.80f, 0.76f, 0.68f}, false, 1, [](int i, int j, int s) { return s == 0 || j == 2 || (i > 0 && i < 5); }}, 3), D = 18;
    // A dome of glass over the middle, round lights beside it, and a tall front with the name.
    for (int i = 0; i < 5; ++i) {
        const float a = 0.294f * f(i), c = 0.294f * f(i + 1);
        ObjectDesc o = Kit::desc("Glass dome", k.place({0, top + 4.2f * (std::sin(a) + std::sin(c)) * 0.5f, 2}), {10 * std::cos(a), 4.2f * (std::sin(c) - std::sin(a)), 10 * std::cos(a)}, M::Glass);
        o.shape = ShapeKind::Cylinder;
        o.fill = 0.02f;
        const float in = (1 - std::cos(c) / std::cos(a)) * 0.5f;
        o.word = Kit::slant(in, in, in, in);
        k.add(o);
    }
    for (float x : {-9.0f, 9.0f}) addRoof(k, Roof::Barrels, {x, top, 3}, 5.6f, 11, 1.4f, {0.55f, 0.58f, 0.60f}, true, 2);
    for (int i = 0; i < 2; ++i) k.painted("Front", {(f(i) - 0.5f) * 6, top + 1.4f, -D * 0.5f + 0.15f}, {6, 2.8f, 0.3f}, M::Concrete, {0.70f, 0.30f, 0.05f}, 0, 0.6f);
    sign(k, Sign::Mall, {0, top + 1.4f, -D * 0.5f - 0.11f}, {8, 2.0f, 0.2f}, {0.55f, 0.18f, 0.03f});
    canopy(k, {3, 0, -D * 0.5f - 2.8f}, 9, 3.6f, 3.2f, {0.70f, 0.30f, 0.05f});
}

void buildCinema(Destruction& d, glm::vec3 at, float front) {
    d.site("Cinema", at);
    Kit k{d, at, front, {0.80f, 0.55f, 0.50f}};
    constexpr float L = 14, D = 16, high = 8, t = 0.36f;
    constexpr int rows = 5;
    const float row = high / rows;
    k.ground({L + 1, 0.5f, D + 1});
    for (int r = 0; r < rows; ++r) {
        const float y = kBase + (f(r) + 0.5f) * row;
        for (float e : {-1.0f, 1.0f}) for (int i = 0; i < 8; ++i) k.part("Brickwork", {e * (L - t) * 0.5f, y, (f(i) - 3.5f) * D / 8}, {t, row, D / 8}, M::Brick);
        for (int i = 0; i < 6; ++i) k.part("Brickwork", {(f(i) - 2.5f) * (L - 2 * t) / 6, y, (D - t) * 0.5f}, {(L - 2 * t) / 6, row, t}, M::Brick);
        for (int i = 0; i < 6; ++i) if (r > 1 || i == 0 || i == 5) k.part("Brickwork", {(f(i) - 2.5f) * (L - 2 * t) / 6, y - (r == 2 ? 0 : 0), -(D - t) * 0.5f}, {(L - 2 * t) / 6, row, t}, M::Brick);
    }
    for (int i = 0; i < 2; ++i) k.bar("Column", {(f(i) - 0.5f) * 4.4f, kBase + row, -(D - t) * 0.5f}, {0.24f, 2 * row, 0.24f}, kGrey);
    for (int i = 0; i < 6; ++i) k.bar("Rafter", {0, kBase + high + 0.25f, (f(i) - 2.5f) * (D - 0.4f) / 5}, {L, 0.5f, 0.26f}, kGrey);
    k.painted("Marquee", {0, kBase + 2 * row + 0.5f, -D * 0.5f - 0.9f}, {9, 0.5f, 1.8f}, M::Wood, {0.75f, 0.45f, 0.04f}, 0.35f, 0.4f);
    addRoof(k, Roof::Vault, {0, kBase + high + 0.50f, 0}, L, D, 3.4f, {0.30f, 0.10f, 0.14f}, true, 3);
    sign(k, Sign::Cinema, {0, kBase + 2 * row + 2.0f, -D * 0.5f - 0.11f}, {7, 1.6f, 0.2f}, {0.45f, 0.03f, 0.10f});
}

// Steel frames over a glazed hall, and a platform roof behind it.
void buildTrainStation(Destruction& d, glm::vec3 at, float front) {
    d.site("Train station", at);
    Kit k{d, at, front, {1.0f, 0.86f, 0.74f}};
    constexpr float bay = 6, D = 12, tall = 7, col = 0.32f, deep = 0.5f;
    constexpr int n = 5;
    const float L = bay * n;
    const glm::vec3 green(0.08f, 0.24f, 0.20f);
    auto X = [&](int i) { return (f(i) - n * 0.5f) * bay; };
    k.ground({L + 1, 0.5f, D + 1});
    for (int i = 0; i <= n; ++i) for (float z : {-1.0f, 0.0f, 1.0f}) if (z != 0 || i == 0 || i == n || i % 2) k.bar("Column", {X(i), kBase + tall * 0.5f, z * D * 0.5f}, {col, tall, col}, green);
    for (int i = 0; i <= n; ++i) {
        if (i == 0 || i == n || i % 2) for (float z : {-1.0f, 1.0f}) k.bar("Rafter", {X(i), kBase + tall - deep * 0.5f, z * D * 0.25f}, {0.26f, deep, D * 0.5f - col}, green);
        else k.bar("Rafter", {X(i), kBase + tall - deep * 0.5f, 0}, {0.26f, deep, D - col}, green);
    }
    for (int i = 0; i < n; ++i) {
        const float x = X(i) + bay * 0.5f, clear = bay - col;
        for (float z : {-1.0f, 1.0f}) k.bar("Beam", {x, kBase + tall - deep * 0.5f, z * D * 0.5f}, {clear, deep, 0.26f}, green);
        for (float z : {-1.0f, 1.0f}) {
            if (i == 2 || (z > 0 && i % 2 == 0)) continue;   // the ways in, and through to the platform
            for (int q = 0; q < 2; ++q) {
                k.part("Brickwork", {x + (f(q) - 0.5f) * clear * 0.5f, kBase + 0.6f, z * D * 0.5f}, {clear * 0.5f, 1.2f, 0.24f}, M::Brick);
                k.part("Window", {x + (f(q) - 0.5f) * clear * 0.5f, kBase + 1.2f + (tall - deep - 1.2f) * 0.5f, z * D * 0.5f}, {clear * 0.5f, tall - deep - 1.2f, 0.04f}, M::Glass);
            }
        }
    }
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) for (int r = 0; r < 3; ++r)
        k.part("Brickwork", {x * L * 0.5f, kBase + (f(r) + 0.5f) * (tall - deep) / 3, z * D * 0.25f}, {0.24f, (tall - deep) / 3, D * 0.5f - col}, M::Brick);
    for (float x : {-10.5f, 10.5f}) addRoof(k, Roof::Mansard, {x, kBase + tall, 0}, 8.6f, D + 0.4f, 3.4f, {0.16f, 0.30f, 0.27f}, true, 1);
    addRoof(k, Roof::Vault, {0, kBase + tall, 0}, 12.2f, D + 0.4f, 4.4f, {0.30f, 0.44f, 0.40f}, true, 2);      // a high round hall between two steep roofs
    k.bar("Sign beam", {0, kBase + tall - 0.10f, -D * 0.5f - 0.25f}, {10, 0.2f, 0.5f}, green);
    sign(k, Sign::Station, {0, kBase + tall + 0.85f, -D * 0.5f - 0.36f}, {10, 1.7f, 0.3f}, green);
    // The platform, with its own roof.
    const float z = D * 0.5f + 5;
    for (int i = 0; i < 4; ++i) k.add(Kit::desc("Platform", k.place({(f(i) - 1.5f) * 9, 0.35f, z}), {9, 0.9f, 5}, M::Concrete), true);
    for (int i = 0; i < 5; ++i) k.bar("Column", {(f(i) - 2) * 8, 0.8f + 1.8f, z}, {0.26f, 3.6f, 0.26f}, green);
    for (int i = 0; i < 4; ++i) k.bar("Beam", {(f(i) - 1.5f) * 8, 4.4f + 0.15f, z}, {8, 0.30f, 0.30f}, green);
    for (int i = 0; i < 6; ++i) for (float e : {-1.0f, 1.0f}) k.sheet("Platform roof", {(f(i) - 2.5f) * 5.6f, 4.75f, z + e * 1.2f}, {5.6f, 0.10f, 2.4f}, {0.30f, 0.42f, 0.38f});
}

void buildStadium(Destruction& d, glm::vec3 at) {
    d.site("Stadium", at);
    Kit k{d, at};
    constexpr int tiers = 4;
    constexpr float run = 1.7f, rise = 1.25f;
    const glm::vec3 seats[] = {{0.08f, 0.22f, 0.50f}, {0.70f, 0.70f, 0.68f}, {0.08f, 0.22f, 0.50f}, {0.62f, 0.05f, 0.04f}};
    // Four stands. Rows of columns, each row higher than the one before, carry long, hollow steps.
    struct Stand { bool alongX; float out; float in; int n; float bay; };
    for (const Stand& s : {Stand{true, -1, 12.4f, 5, 6.4f}, {true, 1, 12.4f, 5, 6.4f}, {false, -1, 13.8f, 3, 6.6f}, {false, 1, 13.8f, 3, 6.6f}}) {
        const float len = f(s.n) * s.bay, mid = s.in + run * tiers * 0.5f;
        auto put = [&](float along, float away) { return s.alongX ? glm::vec3(along, 0, s.out * away) : glm::vec3(s.out * away, 0, along); };
        auto dims = [&](float a, float h, float b) { return s.alongX ? glm::vec3(a, h, b) : glm::vec3(b, h, a); };
        k.footing(put(0, mid), dims(len + 0.8f, 0.5f, run * tiers + 0.8f), kBase);
        for (int r = 0; r < tiers; ++r) {
            const float h = rise * f(r), z = s.in + (f(r) + 0.5f) * run;
            for (int i = 0; r > 0 && i <= s.n; ++i) k.part("Column", put((f(i) - f(s.n) * 0.5f) * (s.bay - 0.12f), z) + glm::vec3(0, kBase + h * 0.5f, 0), dims(0.36f, h, 1.1f), M::Concrete);
            for (int i = 0; i < s.n; ++i) k.painted("Stand", put((f(i) + 0.5f - f(s.n) * 0.5f) * s.bay, z) + glm::vec3(0, kBase + h + rise * 0.5f, 0), dims(s.bay, rise, run), M::Concrete, seats[r], 0, 0.2f);
        }
        const float h = rise * tiers, z = s.in + run * tiers - 0.14f;   // the wall behind the last row
        for (int i = 0; i < s.n; ++i) k.painted("Back wall", put((f(i) + 0.5f - f(s.n) * 0.5f) * s.bay, z) + glm::vec3(0, kBase + h + 0.9f, 0), dims(s.bay, 1.8f, 0.26f), M::Concrete, kWhite, 0, 0.6f);
        if (!s.alongX) continue;
        for (int i = 0; i <= s.n; ++i) {                     // and a roof over the long sides
            k.bar("Column", put((f(i) - f(s.n) * 0.5f) * (s.bay - 0.12f), z - 0.42f) + glm::vec3(0, kBase + h + 1.9f, 0), dims(0.45f, 3.8f, 0.55f), kGrey);
            k.bar("Rafter", put((f(i) - f(s.n) * 0.5f) * (s.bay - 0.12f), z - 1.4f) + glm::vec3(0, kBase + h + 4.0f, 0), dims(0.45f, 0.40f, 3.2f), kGrey);
        }
        for (int i = 0; i < s.n; ++i) for (int q = 0; q < 2; ++q) k.sheet("Roof sheet", put((f(i) + 0.5f - f(s.n) * 0.5f) * (s.bay - 0.12f), z - 0.6f - 1.6f * f(q)) + glm::vec3(0, kBase + h + 4.24f, 0), dims(s.bay - 0.12f, 0.08f, 1.6f), kWhite);
    }
    for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) {        // floodlights in the corners
        const glm::vec3 c(x * 18.6f, 0, z * 17.0f);
        k.footing(c, {2.4f, 0.8f, 2.4f}, kBase);
        for (int i = 0; i < 3; ++i) k.painted("Floodlight mast", c + glm::vec3(0, kBase + 3 + 6 * f(i), 0), glm::vec3(0.6f - 0.1f * f(i), 6, 0.6f - 0.1f * f(i)), M::Steel, kGrey, 0, 0.3f);
        k.painted("Floodlight", c + glm::vec3(0, kBase + 19.0f, 0), {3.0f, 2.0f, 0.4f}, M::Plastic, {1.0f, 0.96f, 0.86f}, 1, 0.3f);
    }
}

// Four posts with rings between them, a long arm for the hook, and a short one with a counterweight.
void buildTowerCrane(Destruction& d, glm::vec3 at) {
    d.site("Tower crane", at);
    Kit k{d, at};
    constexpr float w = 1.6f, part = 4, leg = 0.24f;
    constexpr int n = 9;
    const glm::vec3 yellow(0.80f, 0.50f, 0.04f);
    k.ground({5, 0.9f, 5});
    float y = kBase;
    for (int i = 0; i < n; ++i, y += part) {
        for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) k.painted("Crane mast", {x * w * 0.5f, y + part * 0.5f, z * w * 0.5f}, {leg, part, leg}, M::Steel, yellow, 0, 0.5f);
        for (float e : {-1.0f, 1.0f}) {
            k.painted("Crane mast", {0, y + part - 0.1f, e * w * 0.5f}, {w - leg, 0.2f, 0.16f}, M::Steel, yellow, 0, 0.5f);
            k.painted("Crane mast", {e * w * 0.5f, y + part - 0.1f, 0}, {0.16f, 0.2f, w - leg}, M::Steel, yellow, 0, 0.5f);
        }
    }
    k.painted("Turntable", {0, y + 0.25f, 0}, {2.2f, 0.5f, 2.2f}, M::Steel, kDark, 0, 0.3f);
    k.painted("Crane top", {0, y + 1.25f, 0}, {1.6f, 1.5f, 1.4f}, M::Steel, yellow, 0, 0.12f);
    k.part("Cab window", {0, y + 1.1f, -0.95f}, {1.3f, 1.1f, 0.5f}, M::Glass);
    for (int i = 0; i < 5; ++i) k.painted("Crane arm", {0.8f + 2.4f + 4.8f * f(i), y + 1.4f, 0}, {4.8f, 1.35f - 0.18f * f(i), 0.9f - 0.09f * f(i)}, M::Steel, yellow, 0, 0.035f);
    for (int i = 0; i < 2; ++i) k.painted("Crane arm", {-0.8f - 1.8f - 3.6f * f(i), y + 1.4f, 0}, {3.6f, 1.35f, 1.0f}, M::Steel, yellow, 0, 0.03f);
    k.part("Counterweight", {-6.6f, y + 0.125f, 0}, {2.0f, 1.2f, 1.0f}, M::Concrete);
}

// Carriages on their wheels. They stand on the rails and are held by nothing.
void addTrain(Destruction& d, glm::vec3 at, int cars) {
    const glm::vec3 paint(0.62f, 0.06f, 0.05f);
    d.site("Train", at, true);
    for (int c = 0; c < cars; ++c) {
        Kit k{d, at + glm::vec3((f(c) - f(cars - 1) * 0.5f) * 12.6f, 0, 0)};
        for (float x : {-4.2f, 4.2f}) k.painted("Bogie", {x, 0.45f, 0}, {2.6f, 0.86f, 1.8f}, M::Steel, kDark, 0, 0.35f);
        k.painted("Carriage floor", {0, 0.98f, 0}, {12, 0.20f, 2.7f}, M::Steel, kDark, 0, 0.3f);
        for (float z : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i) {
            k.painted("Carriage side", {(f(i) - 1.5f) * 3, 1.58f, z * 1.31f}, {3, 1.0f, 0.08f}, M::Steel, paint, 0, 0.3f);
            k.part("Window", {(f(i) - 1.5f) * 3, 2.58f, z * 1.31f}, {2.8f, 1.0f, 0.04f}, M::Glass);
            for (float e : {-1.0f, 1.0f}) k.painted("Carriage post", {(f(i) - 1.5f) * 3 + e * 1.45f, 2.58f, z * 1.31f}, {0.10f, 1.0f, 0.08f}, M::Steel, kWhite, 0, 0.5f);
        }
        for (float x : {-1.0f, 1.0f}) k.painted("Carriage end", {x * 5.96f, 2.08f, 0}, {0.08f, 2.0f, 2.54f}, M::Steel, paint, 0, 0.3f);
        for (int i = 0; i < 2; ++i) k.painted("Carriage roof", {(f(i) - 0.5f) * 6, 3.15f, 0}, {6, 0.14f, 2.8f}, M::Steel, {0.55f, 0.57f, 0.58f}, 0, 0.2f);
    }
}
} // namespace fr
