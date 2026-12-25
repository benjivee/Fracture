#include "game/shapes.h"
#include "game/interiors.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <set>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kPi = 3.14159265f, kBase = 0.15f;
constexpr glm::vec3 kRed(0.62f, 0.04f, 0.03f), kWhite(0.84f, 0.84f, 0.82f);
float f(int i) { return static_cast<float>(i); }
glm::vec2 rot(glm::vec2 p, float a) { const glm::vec3 q = glm::angleAxis(a, glm::vec3(0, 1, 0)) * glm::vec3(p.x, 0, p.y); return {q.x, q.z}; }
float yawAlong(glm::vec2 way) { return std::atan2(-way.y, way.x); }      // turns +x into this direction
// Puts quads together, sharing their corners.
struct Weld {
    Shape s;
    int at(glm::vec2 p) {
        for (size_t i = 0; i < s.node.size(); ++i) if (glm::distance(s.node[i], p) < 0.05f) return static_cast<int>(i);
        s.node.push_back(p);
        return static_cast<int>(s.node.size()) - 1;
    }
    void quad(glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 e) { s.cells.push_back({{at(a), at(b), at(c), at(e)}}); }
    Shape done() {                                           // its middle comes to 0, 0
        glm::vec2 lo(1e9f), hi(-1e9f);
        for (glm::vec2 p : s.node) lo = glm::min(lo, p), hi = glm::max(hi, p);
        for (glm::vec2& p : s.node) p -= (lo + hi) * 0.5f;
        return s;
    }
};
} // namespace

Shape gridShape(int nx, int nz, glm::vec2 bay, const std::function<bool(int, int)>& there) {
    Weld w;
    const glm::vec2 o(-f(nx) * bay.x * 0.5f, -f(nz) * bay.y * 0.5f);
    for (int i = 0; i < nx; ++i) for (int j = 0; j < nz; ++j) if (!there || there(i, j)) {
        const glm::vec2 a = o + glm::vec2(f(i), f(j)) * bay, b = a + bay;
        w.quad(a, {b.x, a.y}, b, {a.x, b.y});
    }
    return w.s;
}
Shape ringShape(int sides, float inner, float outer, bool disc) {
    Weld w;
    auto p = [&](int i, float r) { const float a = 2 * kPi * (f(i) + 0.5f) / f(sides) - kPi * 0.5f; return glm::vec2(std::cos(a), std::sin(a)) * r; };
    for (int i = 0; i < sides; ++i) w.quad(p(i - 1, outer), p(i, outer), p(i, inner), p(i - 1, inner));
    w.s.square = false;
    if (disc) w.s.disc = inner * std::cos(kPi / f(sides));
    return w.s;
}
Shape arcShape(int cells, int rows, float bay, float deep, float angle) {
    Weld w;
    const float r = bay * f(cells) / angle;                  // of the middle of the rows; the centre is at -z for a positive angle
    auto p = [&](int i, int j) { const float a = (f(i) / f(cells) - 0.5f) * angle, q = r + (f(j) - f(rows) * 0.5f) * deep; return glm::vec2(std::sin(a) * q, std::cos(a) * q); };
    for (int i = 0; i < cells; ++i) for (int j = 0; j < rows; ++j) w.quad(p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1));
    w.s.square = false;
    return w.done();
}
Shape waveShape(int cells, float bay, float deep, float angle) {
    Weld w;
    const int half = cells / 2;
    const float r = bay * f(half) / angle;
    // The first half bends round a centre at -z, the second round one at +z. Both meet at the origin, where the way is the same.
    for (int side = 0; side < 2; ++side) for (int i = 0; i < half; ++i) for (int j = 0; j < 2; ++j) {
        auto p = [&](int u, int v) {
            const float a = angle * f(u) / f(half), o = (f(v) - 1) * deep, e = side ? 1.0f : -1.0f, q = side ? r - o : r + o;
            return e * glm::vec2(std::sin(a) * q, side ? r - std::cos(a) * q : r - std::cos(a) * q) ;
        };
        w.quad(p(i, j), p(i + 1, j), p(i + 1, j + 1), p(i, j + 1));
    }
    w.s.square = false;
    return w.done();
}
Shape stadiumShape(int cells, float bay, float deep, int round) {
    Weld w;
    const float half = f(cells) * bay * 0.5f, in = deep * 0.42f;
    for (int i = 0; i < cells; ++i) for (int e = 0; e < 3; ++e) {
        const float z[] = {-deep, -in, in, deep}, x = f(i) * bay - half;
        w.quad({x, z[e]}, {x + bay, z[e]}, {x + bay, z[e + 1]}, {x, z[e + 1]});
    }
    for (float e : {-1.0f, 1.0f}) {
        auto p = [&](int i, float r) { const float a = kPi * f(i) / f(round); return glm::vec2(e * (half + std::sin(a) * r), -std::cos(a) * r); };
        for (int i = 0; i < round; ++i) w.quad(p(i, deep), p(i + 1, deep), p(i + 1, in), p(i, in));
        // What is left inside the half circle, as one piece with a straight side.
        w.quad({e * half, -in}, {e * half, in}, p(round - 1, in), p(1, in));
    }
    w.s.square = false;
    return w.s;
}

float addShape(Destruction& d, const ShapeSpec& s, glm::vec3 at, std::vector<std::vector<Furniture>>& inside) {
    Kit k{d, at};
    k.turn = glm::angleAxis(s.yaw, glm::vec3(0, 1, 0));
    const bool high = s.level > 4.5f, bare = s.skin == Skin::Bare || s.skin == Skin::Barrier;
    const float slab = high ? 0.25f : 0.2f, deep = high ? 0.55f : 0.38f, wide = high ? 0.30f : 0.22f, skin = 0.12f, gap = 0.05f, tall = s.level - slab;
    const bool moves = s.twist != 0 || s.wide != nullptr;    // the floors do not lie exactly on top of each other
    const Shape& p = s.plan;
    const bool loose = moves || !p.square;                   // parts at an angle to each other
    const int cells = static_cast<int>(p.cells.size()), nodes = static_cast<int>(p.node.size());
    auto there = [&](int c, int l) {
        if (l >= s.levels) return false;
        if (s.there) for (int u = 0; u <= l; ++u) if (!s.there(c, u)) return false;
        return true;
    };
    auto map = [&](glm::vec2 q, int l) { return rot(q * (s.wide ? s.wide(l) : 1.0f), s.twist * f(l)); };
    auto area = [&](int c) { const auto& n = p.cells[size_t(c)].n; const glm::vec2 a = p.node[size_t(n[2])] - p.node[size_t(n[0])], b = p.node[size_t(n[3])] - p.node[size_t(n[1])]; return std::abs(a.x * b.y - a.y * b.x) * 0.5f; };
    float span = 0;
    for (int c = 0; c < cells; ++c) span += std::sqrt(area(c)) / f(cells);
    const int inner = p.disc > 0 ? cells : 0;                // so many columns share the round floor
    auto near = [&](int n) { return p.disc > 0 && glm::length(p.node[size_t(n)]) < p.disc * 1.3f; };
    // A column is as thick as what stands on it asks for.
    auto thickness = [&](int n, int l) {
        float load = 0;
        for (int u = l; u < s.levels; ++u) {
            const float w = s.wide ? s.wide(u) * s.wide(u) : 1.0f;
            for (int c = 0; c < cells; ++c) if (const auto& q = p.cells[size_t(c)].n; std::find(q, q + 4, n) != q + 4 && there(c, u)) load += area(c) * 0.25f * w;
            if (near(n)) load += kPi * p.disc * p.disc / f(inner) * w;
        }
        return high ? std::clamp(0.30f + s.heavy * std::sqrt(load * span) * 0.036f, 0.40f, 2.0f) : std::clamp(0.20f + s.heavy * std::sqrt(load * span) * 0.030f, 0.30f, 1.0f);
    };
    struct Edge { int a, b, cell, other; };                  // the outside is to the right of a -> b as the cells go round
    // The foundation.
    if (p.square && cells > 1) {
        for (int c = 0; c < cells; ++c) {
            const auto& n = p.cells[size_t(c)].n;
            const glm::vec2 a = p.node[size_t(n[0])], b = p.node[size_t(n[2])], m = (a + b) * 0.5f, z = glm::abs(b - a);
            k.add(Kit::desc("Foundation", k.place({m.x, kBase - 0.3f, m.y}), {z.x + (high ? 1.6f : 1.0f), 0.6f, z.y + (high ? 1.6f : 1.0f)}, M::Concrete), true);
        }
    } else if (p.disc > 0) {
        float r = 0;
        for (glm::vec2 q : p.node) r = std::max(r, glm::length(q));
        ObjectDesc o = Kit::desc("Foundation", k.place({0, kBase - 0.3f, 0}), {2 * r + 1.4f, 0.6f, 2 * r + 1.4f}, M::Concrete);
        o.shape = ShapeKind::Cylinder;
        k.add(o, true);
    }
    // A piece of floor as a box in its own direction: middle, yaw, width at its first side and at its last, depth.
    struct Piece { glm::vec2 mid; float yaw, first, last, deep; bool ahead; };      // ahead: the first side is at -z in its own direction
    auto piece = [&](int c, int l) {
        const auto& n = p.cells[size_t(c)].n;
        const glm::vec2 a = map(p.node[size_t(n[0])], l), b = map(p.node[size_t(n[1])], l), e = map(p.node[size_t(n[2])], l), g = map(p.node[size_t(n[3])], l);
        const glm::vec2 way = glm::normalize(b - a), m0 = (a + b) * 0.5f, m1 = (e + g) * 0.5f;
        return Piece{(m0 + m1) * 0.5f, yawAlong(way), glm::distance(a, b), glm::distance(e, g), glm::distance(m0, m1), glm::dot(rot({0, 1}, yawAlong(way)), m1 - m0) > 0};
    };
    auto slabOf = [&](const Piece& q, float y, float h, float grow, const char* name) {
        const float w = (q.first + q.last) * 0.5f;
        ObjectDesc o = Kit::desc(name, k.place({q.mid.x, y, q.mid.y}), {w + grow, h, q.deep + grow}, M::Concrete);
        o.at.rot = glm::angleAxis(q.yaw, glm::vec3(0, 1, 0));
        if (std::abs(q.first - q.last) > 0.05f) o.word = Kit::wedge((q.first - q.last) / (q.first + q.last) * (q.ahead ? 1.0f : -1.0f));
        return o;
    };
    if (!p.square && p.disc == 0) for (int c = 0; c < cells; ++c) k.add(slabOf(piece(c, 0), kBase - 0.3f, 0.6f, 0.9f, "Foundation"), true);

    const int doorSide = [&] {                               // the outer side that looks most to -z, and stands nearest to the middle
        float best = 1e9f;
        int pick = 0;
        for (int c = 0; c < cells; ++c) for (int e = 0; e < 4; ++e) {
            const auto& n = p.cells[size_t(c)].n;
            const glm::vec2 a = p.node[size_t(n[e])], b = p.node[size_t(n[(e + 1) % 4])], m = (a + b) * 0.5f, dir = glm::normalize(b - a);
            bool shared = false;
            for (int o = 0; o < cells; ++o) if (o != c) { const auto& q = p.cells[size_t(o)].n; shared |= std::find(q, q + 4, n[e]) != q + 4 && std::find(q, q + 4, n[(e + 1) % 4]) != q + 4; }
            if (shared || (p.disc > 0 && e == 2) || !there(c, 0)) continue;
            glm::vec2 centre(0);
            for (int i = 0; i < 4; ++i) centre += p.node[size_t(n[i])] * 0.25f;
            glm::vec2 out(dir.y, -dir.x);
            if (glm::dot(out, m - centre) < 0) out = -out;
            const float score = out.y * 6 + std::abs(m.x) + m.y * 0.1f;
            if (score < best) best = score, pick = c * 4 + e;
        }
        return pick;
    }();

    std::vector<ObjectId> lower(size_t(cells), kNoObject), under(size_t(nodes), kNoObject);       // the floors and columns of the level below
    ObjectId lowerDisc = kNoObject;
    std::vector<char> middle(size_t(nodes), 0);              // columns inside of the lowest level stay in line where a terrace lays them bare
    std::set<std::pair<int, int>> before;                    // the outer sides of the level below
    for (int l = 0; l < s.levels; ++l) {
        const float y = kBase + s.level * f(l), top = y + tall;
        const bool covered = l > 0 && !bare;
        auto hide = [&](ObjectDesc o, bool h) { o.inside = h && covered; return o; };
        // The sides of this level: which are outside, which lie between two pieces.
        std::map<std::pair<int, int>, Edge> sides;
        for (int c = 0; c < cells; ++c) if (there(c, l)) for (int e = 0; e < 4; ++e) {
            const int a = p.cells[size_t(c)].n[e], b = p.cells[size_t(c)].n[(e + 1) % 4];
            auto [it, fresh] = sides.insert({std::minmax(a, b), {a, b, c, -1}});
            if (!fresh) it->second.other = c;
        }
        auto outer = [&](const Edge& e) { return e.other < 0 && !(near(e.a) && near(e.b)); };
        // Which way is out, for every corner: columns stand with their faces on the edge of the floor.
        std::vector<glm::vec2> pos(size_t(nodes), glm::vec2(1e9f)), push(size_t(nodes), glm::vec2(0));
        std::vector<int> norms(size_t(nodes), 0);
        std::vector<glm::vec2> n0(size_t(nodes), glm::vec2(0)), n1 = n0;
        auto out = [&](const Edge& e) {
            const glm::vec2 a = map(p.node[size_t(e.a)], l), b = map(p.node[size_t(e.b)], l), dir = glm::normalize(b - a);
            glm::vec2 c(0);
            for (int q : p.cells[size_t(e.cell)].n) c += map(p.node[size_t(q)], l) * 0.25f;
            const glm::vec2 v(dir.y, -dir.x);
            return glm::dot(v, (a + b) * 0.5f - c) < 0 ? -v : v;
        };
        for (auto& [key, e] : sides) {
            for (int n : {e.a, e.b}) if (pos[size_t(n)].x > 1e8f) pos[size_t(n)] = map(p.node[size_t(n)], l);
            if (outer(e)) for (int n : {e.a, e.b}) { (norms[size_t(n)]++ ? n1 : n0)[size_t(n)] = out(e); }
        }
        std::vector<float> thick(size_t(nodes), 0.0f);
        for (int n = 0; n < nodes; ++n) if (pos[size_t(n)].x < 1e8f) {
            thick[size_t(n)] = thickness(n, l);
            if (norms[size_t(n)] > 1) push[size_t(n)] = (n0[size_t(n)] + n1[size_t(n)]) / std::max(0.4f, 1 + glm::dot(n0[size_t(n)], n1[size_t(n)]));
            else push[size_t(n)] = n0[size_t(n)];
            if (l == 0) middle[size_t(n)] = norms[size_t(n)] == 0;
            if (!middle[size_t(n)]) pos[size_t(n)] -= push[size_t(n)] * thick[size_t(n)] * 0.5f;
        }
        const float spin = s.twist * f(l);
        std::vector<ObjectId> column(size_t(nodes), kNoObject), floors(size_t(cells), kNoObject);
        for (int n = 0; n < nodes; ++n) if (thick[size_t(n)] > 0) {
            ObjectDesc o = Kit::desc("Column", k.place({pos[size_t(n)].x, y + tall * 0.5f, pos[size_t(n)].y}), {thick[size_t(n)], tall, thick[size_t(n)]}, M::Concrete);
            if (p.square) o.at.rot = glm::angleAxis(spin, glm::vec3(0, 1, 0));
            else o.shape = ShapeKind::Cylinder;
            if (!loose) { column[size_t(n)] = k.add(hide(o, true)); continue; }
            // Boxes at an angle to each other do not know where they really touch, so everything is fixed by name: on the floors around it, on the column below.
            const ObjectId id = column[size_t(n)] = d.part(k.turned(hide(o, true)));
            if (l == 0) { d.joinTouching(id, true); continue; }
            const bool carried = d.join(id, under[size_t(n)], grip::Cast, slab + 0.02f);
            for (int c = 0; c < cells; ++c) if (const auto& q = p.cells[size_t(c)].n; std::find(q, q + 4, n) != q + 4) d.join(id, lower[size_t(c)], carried ? grip::Cleats : grip::Cast);
            if (near(n)) d.join(id, lowerDisc, carried ? grip::Cleats : grip::Cast);
        }
        std::map<std::pair<int, int>, ObjectId> beams;
        for (auto& [key, e] : sides) {
            const glm::vec2 a = pos[size_t(e.a)], b = pos[size_t(e.b)], way = glm::normalize(b - a);
            const float ta = thick[size_t(e.a)] * 0.5f, tb = thick[size_t(e.b)] * 0.5f, len = glm::distance(a, b) - ta - tb;
            if (len < 0.15f) continue;
            const glm::vec2 m = a + way * (ta + len * 0.5f);
            ObjectDesc o = Kit::desc("Beam", k.place({m.x, top - deep * 0.5f, m.y}), {len, deep, wide}, M::Steel);
            o.at.rot = glm::angleAxis(yawAlong(way), glm::vec3(0, 1, 0));
            o.fill = 0.25f;
            o.profile = true;
            o.surface = static_cast<int>(Surface::PaintedSmooth);
            o.tint = s.frame;
            const ObjectId id = d.part(k.turned(hide(o, true)));
            beams[key] = id;
            for (int n : {e.a, e.b}) d.join(id, column[size_t(n)], grip::Bolted, 0.24f * thick[size_t(n)] + 0.02f);
        }
        for (int c = 0; c < cells; ++c) if (there(c, l)) {
            ObjectDesc o = slabOf(piece(c, l), top + slab * 0.5f, slab, 0, "Floor");
            o.fill = high ? 0.6f : 0.8f;
            o = hide(o, l + 1 < s.levels && there(c, l + 1) && !moves);
            if (!loose) { floors[size_t(c)] = d.part(k.turned(o)); d.joinTouching(floors[size_t(c)], true, &grip::Cleats); continue; }
            const ObjectId id = floors[size_t(c)] = d.part(k.turned(o));
            for (int e = 0; e < 4; ++e) {
                const int a = p.cells[size_t(c)].n[e], b = p.cells[size_t(c)].n[(e + 1) % 4];
                d.join(id, column[size_t(a)], grip::Cast);
                if (const auto it = beams.find(std::minmax(a, b)); it != beams.end()) d.join(id, it->second, grip::Cleats);
            }
        }
        ObjectId disc = kNoObject;
        if (p.disc > 0) {
            const float r = p.disc * (s.wide ? s.wide(l) : 1.0f);
            ObjectDesc o = Kit::desc("Floor", k.place({0, top + slab * 0.5f, 0}), {2 * r, slab, 2 * r}, M::Concrete);
            o.shape = ShapeKind::Cylinder;
            o.fill = high ? 0.6f : 0.8f;
            disc = d.part(k.turned(hide(o, l + 1 < s.levels)));
            for (int n = 0; n < nodes; ++n) if (near(n)) d.join(disc, column[size_t(n)], grip::Cast);
        }
        lower = floors, lowerDisc = disc, under = column;
        const glm::vec2 lift = s.lift >= 0 ? piece(s.lift, 0).mid : glm::vec2(0);
        if (s.levels > 1) addLift(k, {lift.x, y, lift.y}, covered);
        if (bare && s.skin == Skin::Bare) continue;

        // The skin. Neighbours meet at the corners.
        const bool curtain = s.skin == Skin::Glass || s.skin == Skin::Stone;
        for (auto& [key, e] : sides) {
            if (!outer(e)) continue;
            const glm::vec2 v = out(e), a = map(p.node[size_t(e.a)], l), b = map(p.node[size_t(e.b)], l), dir = glm::normalize(b - a);
            const float len = glm::distance(a, b), yaw = yawAlong(dir);
            auto reach = [&](int n, glm::vec2 away) {        // how far it goes past its corner to meet the next one
                if (norms[size_t(n)] < 2) return 0.0f;
                const glm::vec2 w = glm::distance(n0[size_t(n)], v) < 1e-3f ? n1[size_t(n)] : n0[size_t(n)];
                const float c = glm::dot(v, w), t = std::sqrt(std::max(0.0f, (1 - c) / std::max(0.05f, 1 + c)));
                return skin * t * (glm::dot(w, away) > 0 ? 0.96f : -1.0f);
            };
            const float ra = reach(e.a, -dir), rb = reach(e.b, dir), full = len + ra + rb;
            auto put = [&](ObjectDesc o, float t, float h, float w, float up, float thickIs, float off) {
                const glm::vec2 m = (a + b) * 0.5f + dir * (t + (rb - ra) * 0.5f) + v * off;
                o.at.pos = k.place({m.x, y + h, m.y});
                o.at.rot = glm::angleAxis(yaw, glm::vec3(0, 1, 0));
                o.size = {w, up, thickIs};
                o.hung = s.skin != Skin::Barrier;
                k.add(o);
            };
            const bool door = l == 0 && sides.count(key) && e.cell == doorSide / 4 && key == std::pair<int, int>(std::minmax(p.cells[size_t(e.cell)].n[doorSide % 4], p.cells[size_t(e.cell)].n[(doorSide % 4 + 1) % 4]));
            auto paint = [&](const char* name, M m, glm::vec3 c, float fill) { ObjectDesc o = Kit::desc(name, {}, {}, m); o.surface = static_cast<int>(Surface::PaintedSmooth); o.tint = c; o.fill = fill; return o; };
            if (s.skin == Skin::Barrier) { if (!door) put(paint("Barrier", M::Concrete, s.paint, 1), 0, 0.5f, len - thick[size_t(e.a)] - thick[size_t(e.b)] - 0.1f, 1.0f, 0.14f, -0.12f); continue; }
            if (curtain) {
                if (l == 0) {
                    if (door) continue;
                    for (int q = 0; q < 2; ++q) put(Kit::desc("Window", {}, {}, M::Glass), (f(q) - 0.5f) * len * 0.5f, tall * 0.5f, len * 0.5f - 0.02f, tall, 0.04f, 0.04f);
                    continue;
                }
                ObjectDesc o = Kit::desc("Facade", {}, {}, s.skin == Skin::Glass ? M::Glass : M::Concrete);
                o.surface = static_cast<int>(s.skin == Skin::Glass ? Surface::Curtain : Surface::Punched);
                o.tint = s.paint;
                o.fill = s.skin == Skin::Glass ? 0.20f : 0.25f;
                o.light = 0.10f;
                // Where the level below has the same outline it hangs down over its floor. On a step it stands on the roof below, and where the floors move it hangs from its own.
                if (moves) put(o, 0, s.level * 0.5f + 0.01f, full, s.level - 0.02f, skin, skin * 0.5f);
                else { const float under = before.count(key) ? slab : 0; put(o, 0, (tall - gap - under) * 0.5f, full, tall - gap + under, skin, skin * 0.5f); }
                continue;
            }
            // Ribbons of windows between ribbons of wall.
            const float low = 0.95f, sill = high ? tall - 0.9f : tall - deep;
            if (!before.count(key) && !door) put(paint("Panel", M::Concrete, s.paint, 0.35f), 0, low * 0.5f, full, low, skin, skin * 0.5f);
            if (!door) for (int q = 0; q < 2; ++q) put(Kit::desc("Window", {}, {}, M::Glass), (f(q) - 0.5f) * len * 0.5f, (low + sill) * 0.5f, len * 0.5f - 0.02f, sill - low - 0.01f, 0.03f, skin * 0.5f);
            put(paint("Panel", M::Concrete, s.paint, 0.35f), 0, (sill + s.level + low) * 0.5f, full, s.level + low - sill, skin, skin * 0.5f);
        }
        before.clear();
        for (auto& [key, e] : sides) if (outer(e)) before.insert(key);
        if (s.skin == Skin::Barrier) continue;
        // Rooms, and in every piece what belongs there.
        if (l > 0 || !curtain) {
            int n = 0;
            static const glm::vec3 paints[] = {{0.92f, 0.89f, 0.80f}, {0.62f, 0.78f, 0.82f}, {0.92f, 0.72f, 0.52f}, {0.68f, 0.82f, 0.62f}};
            for (auto& [key, e] : sides) {
                if (e.other < 0 || (n++ + l) % 3 == 0) continue;
                const glm::vec2 a = pos[size_t(e.a)], b = pos[size_t(e.b)], way = glm::normalize(b - a);
                const float ta = thick[size_t(e.a)] * 0.5f, len = glm::distance(a, b) - ta - thick[size_t(e.b)] * 0.5f;
                if (len < 1.9f || (s.lift >= 0 && s.twist != 0)) continue;
                const glm::vec2 m = a + way * (ta + len * 0.5f);
                Kit q = k.at({m.x, 0, m.y}, yawAlong(way));
                addRoomWall(q, true, {0, y, 0}, len, std::min(3.0f, tall - deep), n % 2, covered, paints[l % 4]);
            }
        }
        if (l % 4 == 0 || inside.empty()) inside.emplace_back();
        for (int c = 0; c < cells; ++c) if (there(c, l) && c != s.lift) {
            const Piece q = piece(c, l);
            const float room = std::min(q.deep, (q.first + q.last) * 0.5f) - 0.5f;      // what does not fit in the narrow end stays away: fitted()
            if (room < 2.6f || (l == 0 && c == doorSide / 4)) continue;
            if (l == 0 && c % 2) continue;
            Kit b = k.at({q.mid.x, 0, q.mid.y}, q.yaw);
            const int v = c * 3 + l * 7;
            constexpr Room offices[] = {Room::Office, Room::Office, Room::Meeting, Room::Office, Room::Lounge, Room::Archive, Room::Office};
            const float fat = *std::max_element(thick.begin(), thick.end());
            furnishBay(inside.back(), b, {0, y, 0}, room + 0.5f - 2 * std::max(0.0f, fat - 0.75f), l == 0 && curtain ? Room::Lobby : s.beds ? (v % 6 == 4 ? Room::Lounge : Room::Bedroom) : offices[v % 7], v);
        }
    }

    // ------------------------------------------------------------ the top
    const int l = s.levels - 1;
    const float roof = kBase + s.level * f(s.levels), shrink = s.wide ? s.wide(l) : 1.0f;
    const glm::vec2 lift = s.lift >= 0 ? piece(s.lift, 0).mid : glm::vec2(0);
    if (s.levels > 1 && s.top != Top::Dome && s.top != Top::Cone && s.top != Top::Pyramid) addLift(k, {lift.x, roof, lift.y}, false);
    float r = 0;
    for (int c = 0; c < cells; ++c) if (there(c, l)) for (int n : p.cells[size_t(c)].n) r = std::max(r, glm::length(p.node[size_t(n)]) * shrink);
    int first = 0;
    while (first + 1 < cells && (!there(first, l) || first == s.lift)) ++first;
    const Piece on = piece(first, l);
    auto units = [&](glm::vec2 m) { k.sheet("Roof unit", {m.x, roof + 0.9f, m.y}, {2.6f, 1.8f, 2.2f}, {0.50f, 0.52f, 0.53f}); };
    if (s.top == Top::Mast) {
        const glm::vec2 m = p.disc > 0 ? glm::vec2(0, 0) : on.mid;
        const float w = p.disc > 0 ? 2.4f : 1.6f, y = p.disc > 0 ? roof + 2.6f : roof;
        if (p.disc > 0) { k.drum("Lantern", {0, roof, p.disc * 0.0f + 2.4f}, 1.0f, 1.0f, 0.4f, M::Concrete, kWhite); units({0, -r * 0.55f}); }
        const glm::vec3 foot(m.x, 0, p.disc > 0 ? 2.4f : m.y);
        const float base = p.disc > 0 ? roof + 0.4f : y;
        for (int i = 0; i < 4; ++i) k.drum("Mast", {foot.x, base + s.mast * 0.25f * f(i), foot.z}, w * 0.25f * (1 - 0.2f * f(i)), w * 0.25f * (0.8f - 0.2f * f(i) + (i == 3 ? 0.02f : 0)), s.mast * 0.25f, M::Steel, i % 2 ? kRed : kWhite, 0.12f);
        k.painted("Lamp", {foot.x, base + s.mast + 0.2f, foot.z}, {0.35f, 0.4f, 0.35f}, M::Plastic, {0.95f, 0.05f, 0.03f}, 1);
    } else if (s.top == Top::Dome) addDome(k, {0, roof, 0}, r * 0.86f, r * 0.80f, s.frame, 6);
    else if (s.top == Top::Cone) addCone(k, {0, roof, 0}, r * 0.96f, r * 1.5f, s.frame, 4);
    else if (s.top == Top::Pyramid) {                        // on a square plan, in courses
        const float w = r * 1.3f, h = r * 1.25f;
        Kit q = k.at({0, 0, 0}, s.twist * f(l));
        for (int i = 0; i < 4; ++i) q.course("Pyramid", {0, roof + h * (f(i) + 0.5f) / 4, 0}, {w * (1 - 0.25f * f(i)), h / 4, w * (1 - 0.25f * f(i))}, glm::vec2(std::max(0.1f, w * (0.75f - 0.25f * f(i)))), M::Steel, s.frame, 0.05f / w);
    } else {
        // Along the edges of the roof: a crown of blades, a garden with hedges, or a rail of glass.
        int n = 0;
        for (int c = 0; c < cells; ++c) if (there(c, l)) for (int e = 0; e < 4; ++e) {
            const int a = p.cells[size_t(c)].n[e], b = p.cells[size_t(c)].n[(e + 1) % 4];
            int count = 0;
            for (int o = 0; o < cells; ++o) if (there(o, l)) { const auto& q = p.cells[size_t(o)].n; count += std::find(q, q + 4, a) != q + 4 && std::find(q, q + 4, b) != q + 4; }
            if (count > 1 || (near(a) && near(b))) continue;
            const glm::vec2 A = map(p.node[size_t(a)], l), B = map(p.node[size_t(b)], l), dir = glm::normalize(B - A), m = (A + B) * 0.5f, mid = [&] { glm::vec2 q(0); for (int i : p.cells[size_t(c)].n) q += map(p.node[size_t(i)], l) * 0.25f; return q; }();
            glm::vec2 v(dir.y, -dir.x);
            if (glm::dot(v, m - mid) < 0) v = -v;
            const float len = glm::distance(A, B);
            Kit q = k.at({m.x, 0, m.y}, yawAlong(dir));
            const float in = glm::dot(glm::vec2(rot({0, 1}, yawAlong(dir))), v) > 0 ? -1.0f : 1.0f;       // which side of it the roof is on
            if (s.top == Top::Crown) for (int i = 0; i < 3; ++i) q.painted("Crown", {(f(i) - 1) * len / 3, roof + 1.2f + 0.6f * f((n + i) % 3), in * 0.35f}, {len / 3 - 0.35f, 2.4f + 1.2f * f((n + i) % 3), 0.18f}, s.skin == Skin::Glass ? M::Steel : M::Concrete, s.skin == Skin::Glass ? glm::vec3(0.62f, 0.64f, 0.66f) : s.paint * 1.1f, 0, s.skin == Skin::Glass ? 0.2f : 0.5f);
            else if (s.top == Top::Garden) { q.painted("Hedge", {0, roof + 0.45f, in * 0.75f}, {len - 1.8f, 0.9f, 0.7f}, M::Wood, n % 2 ? glm::vec3(0.07f, 0.15f, 0.04f) : glm::vec3(0.10f, 0.19f, 0.05f), 0, 0.06f); }
            else if (s.top == Top::Slope) {                  // a tilted roof over the outer pieces
                ObjectDesc o = Kit::desc("Roof", q.place({0, roof + 1.1f, in * on.deep * 0.25f}), {len - 0.02f, 2.2f, on.deep * 0.48f}, M::Steel);
                o.surface = static_cast<int>(Surface::PaintedSmooth);
                o.tint = s.frame;
                o.fill = 0.012f;
                o.word = in > 0 ? Kit::slant(0, 0, 0.94f, 0) : Kit::slant(0, 0, 0, 0.94f);
                if (std::abs(on.first - on.last) < 0.05f) q.add(o);
            } else if (s.top == Top::Ring) { ObjectDesc o = Kit::desc("Screen", q.place({0, roof + 0.55f, in * 0.12f}), {len - 0.3f, 1.1f, 0.05f}, M::Glass); q.add(o); }
            else if (s.skin != Skin::Banded) q.painted("Parapet", {0, roof + 0.35f, in * 0.16f}, {len - 0.36f, 0.7f, 0.2f}, M::Concrete, s.skin == Skin::Glass ? glm::vec3(0.45f) : s.paint, 0, 0.6f);
            ++n;
        }
        if (s.top != Top::Garden && s.top != Top::Slope && !bare) units(p.disc > 0 ? glm::vec2(0, 2.8f) : on.mid);
        if (s.top == Top::Garden) for (int c = 0, z = 0; c < cells; ++c) if (there(c, l) && c != s.lift && ++z % 2) {      // small trees in tubs
            const glm::vec2 m = piece(c, l).mid;
            k.drum("Tub", {m.x, roof, m.y}, 0.6f, 0.7f, 0.6f, M::Concrete, kWhite, 0.5f);
            k.drum("Bush", {m.x, roof + 0.6f, m.y}, 0.65f, 0.25f, 1.7f, M::Wood, {0.08f, 0.20f, 0.05f}, 0.05f);
        }
    }
    return roof;
}

float buildShape(Destruction& d, const ShapeSpec& s, glm::vec3 at) {
    const int own = d.site(s.name, at);
    std::vector<std::vector<Furniture>> inside;
    const float top = addShape(d, s, at, inside);
    for (const auto& list : inside) if (!list.empty()) furnishTower(d, at, own, list);
    return top;
}

void addRoof(Kit& k, Roof kind, glm::vec3 at, float L, float D, float high, glm::vec3 paint, bool metal, int pieces) {
    const M m = metal ? M::Steel : M::Wood;
    const float fill = (metal ? 0.005f : 0.05f) / std::max(0.3f, high) * 1.6f;       // thin boards over an empty loft
    // A block whose sides lean in, by how many metres at -x, +x, -z, +z.
    auto lean = [&](glm::vec3 mid, glm::vec3 size, glm::vec4 in, glm::vec3 c) {
        ObjectDesc o = Kit::desc("Roof", k.place(at + mid + glm::vec3(0, size.y * 0.5f, 0)), size, m);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = c;
        o.fill = fill;
        o.word = k.front < 0 ? Kit::slant(in.x / size.x, in.y / size.x, in.w / size.z, in.z / size.z) : Kit::slant(in.x / size.x, in.y / size.x, in.z / size.z, in.w / size.z);
        k.add(o);
    };
    const float w = L / f(pieces);
    auto along = [&](const std::function<void(float, int)>& one) { for (int i = 0; i < pieces; ++i) one((f(i) + 0.5f) * w - L * 0.5f, i); };
    const glm::vec3 dark = paint * 0.88f;
    switch (kind) {
    case Roof::None: break;
    case Roof::Gable: along([&](float x, int i) { lean({x, 0, 0}, {w, high, D}, {0, 0, D * 0.5f, D * 0.5f}, i % 2 ? dark : paint); }); break;
    case Roof::Across: for (int i = 0; i < 2; ++i) lean({0, 0, (f(i) - 0.5f) * D * 0.5f}, {L, high, D * 0.5f}, {L * 0.5f, L * 0.5f, 0, 0}, i ? dark : paint); break;
    case Roof::Hip: along([&](float x, int i) { lean({x, 0, 0}, {w, high, D}, {i ? 0 : w * 0.62f, i + 1 < pieces ? 0 : w * 0.62f, D * 0.5f, D * 0.5f}, paint); }); break;
    case Roof::Mansard:
        along([&](float x, int i) { lean({x, 0, 0}, {w, high * 0.72f, D}, {i ? 0 : 0.7f, i + 1 < pieces ? 0 : 0.7f, 0.8f, 0.8f}, paint); });
        lean({0, high * 0.72f, 0}, {L - 1.4f, high * 0.28f, D - 1.6f}, {(L - 1.4f) * 0.25f, (L - 1.4f) * 0.25f, (D - 1.6f) * 0.42f, (D - 1.6f) * 0.42f}, dark);
        break;
    case Roof::Shed: along([&](float x, int i) { lean({x, 0, 0}, {w, high, D}, {0, 0, D * 0.93f, 0}, i % 2 ? dark : paint); }); break;
    case Roof::Saltbox: along([&](float x, int i) { lean({x, 0, 0}, {w, high, D}, {0, 0, D * 0.25f, D * 0.75f}, i % 2 ? dark : paint); }); break;
    case Roof::Gambrel:
        along([&](float x, int i) { lean({x, 0, 0}, {w, high * 0.6f, D}, {0, 0, D * 0.125f, D * 0.125f}, i % 2 ? dark : paint); });
        along([&](float x, int i) { lean({x, high * 0.6f, 0}, {w, high * 0.4f, D * 0.75f}, {0, 0, D * 0.375f, D * 0.375f}, i % 2 ? paint : dark); });
        break;
    case Roof::Pyramid:
        lean({0, 0, 0}, {L, high * 0.5f, D}, {L * 0.25f, L * 0.25f, D * 0.25f, D * 0.25f}, paint);
        lean({0, high * 0.5f, 0}, {L * 0.5f, high * 0.5f, D * 0.5f}, {L * 0.25f, L * 0.25f, D * 0.25f, D * 0.25f}, dark);
        break;
    case Roof::Vault: {
        const int n = 4;
        for (int r = 0; r < n; ++r) {
            const float a = kPi * 0.5f * f(r) / f(n), b = kPi * 0.5f * f(r + 1) / f(n), low = D * std::cos(a), top = r + 1 < n ? D * std::cos(b) : 0, y = high * std::sin(a);
            along([&](float x, int i) { lean({x, y, 0}, {w, high * std::sin(b) - y, low}, {0, 0, (low - top) * 0.5f, (low - top) * 0.5f}, i % 2 ? dark : paint); });
        }
        break;
    }
    case Roof::Butterfly: along([&](float x, int i) { lean({x, 0, -D * 0.25f}, {w, high, D * 0.5f}, {0, 0, 0, D * 0.47f}, i % 2 ? dark : paint); lean({x, 0, D * 0.25f}, {w, high * 0.7f, D * 0.5f}, {0, 0, D * 0.47f, 0}, i % 2 ? dark : paint); }); break;
    case Roof::Saw: along([&](float x, int) { lean({x, 0, 0}, {w, high, D}, {0, w * 0.93f, 0, 0}, paint); }); break;
    case Roof::Barrels: along([&](float x, int i) {
        for (int r = 0; r < 3; ++r) {
            const float a = kPi * 0.5f * f(r) / 3, b = kPi * 0.5f * f(r + 1) / 3, low = w * std::cos(a), top = r < 2 ? w * std::cos(b) : 0, y = high * std::sin(a);
            lean({x, y, 0}, {low, high * std::sin(b) - y, D}, {(low - top) * 0.5f, (low - top) * 0.5f, 0, 0}, i % 2 ? dark : paint);
        }
    }); break;
    case Roof::Monitor:                                      // a low roof with a raised, glazed middle
        along([&](float x, int i) { lean({x, 0, 0}, {w, high * 0.4f, D}, {0, 0, D * 0.3f, D * 0.3f}, i % 2 ? dark : paint); });
        along([&](float x, int) { k.part("Window", at + glm::vec3(x, high * 0.4f + high * 0.15f, 0), {w - 0.06f, high * 0.3f, D * 0.32f}, M::Glass); });
        along([&](float x, int i) { lean({x, high * 0.7f, 0}, {w, high * 0.3f, D * 0.42f}, {0, 0, D * 0.21f, D * 0.21f}, i % 2 ? paint : dark); });
        break;
    }
}

void addDome(Kit& k, glm::vec3 at, float r, float high, glm::vec3 paint, int courses, bool finial) {
    auto R = [&](int i) { return r * std::cos(kPi * 0.5f * f(i) / (f(courses) + 0.35f)); };
    auto Y = [&](int i) { return high * std::sin(kPi * 0.5f * f(i) / (f(courses) + 0.35f)); };
    for (int i = 0; i < courses; ++i) k.drum("Dome", at + glm::vec3(0, Y(i), 0), R(i), R(i + 1), Y(i + 1) - Y(i), M::Steel, paint * (i % 2 ? 0.94f : 1.0f), 0.007f / r);
    if (finial) {
        const float y = Y(courses), w = std::max(0.25f, R(courses));
        k.drum("Lantern", at + glm::vec3(0, y, 0), w, w, w * 1.4f, M::Concrete, kWhite, 0.06f);
        k.drum("Lantern", at + glm::vec3(0, y + w * 1.4f, 0), w * 1.15f, 0.05f, w * 1.6f, M::Steel, paint * 0.8f, 0.1f);
    }
}
void addCone(Kit& k, glm::vec3 at, float r, float high, glm::vec3 paint, int courses) {
    for (int i = 0; i < courses; ++i) k.drum("Spire", at + glm::vec3(0, high * f(i) / f(courses), 0), r * (1 - f(i) / f(courses)), std::max(0.04f, r * (1 - f(i + 1) / f(courses))), high / f(courses), M::Steel, paint * (i % 2 ? 0.93f : 1.0f), 0.03f / r);
}
} // namespace fr
