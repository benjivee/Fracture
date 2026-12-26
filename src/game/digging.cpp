#include "game/digging.h"
#include "physics/land.h"
#include <algorithm>
#include <cmath>

namespace fr {
std::vector<dig::Hole> holesIn(const std::vector<Object>& world) {
    std::vector<dig::Hole> out;
    for (const Object& o : world) if (o.alive && o.desc.shape == ShapeKind::Land && o.desc.cell == dig::kMark) out.push_back({{o.curr.pos.x, o.curr.pos.z}, o.desc.size.x, o.desc.size.y});
    return out;
}

void Digging::reset(const std::vector<Water::Pool>& pools) {
    pits_.clear();
    tiles_.clear();
    ground_.read(physics_.objects());
    for (const Water::Pool& p : pools) ground_.keep(p.lo - 1.0f, p.hi + 1.0f);
    // The river in the canyon, the lake and the dam.
    ground_.keep({land::kRiver - 15, land::kDam}, {land::kRiver + 15, land::kCanyonHi.y});
    ground_.keep(land::kCanyonLo, {land::kCanyonHi.x, land::kDam + 12});
    ground_.keep(land::kRocksLo + glm::vec2(92, -1), {land::kRocksHi.x - 8, land::kBunkerBack + 2});                    // the halls below the rock
    hills_.assign(land::Count, kNoObject);
    const auto& all = physics_.objects();
    for (ObjectId i = 0; i < all.size(); ++i) if (all[i].alive && all[i].desc.shape == ShapeKind::Land && all[i].desc.cell < land::Count) hills_[static_cast<size_t>(all[i].desc.cell)] = i;
    physics_.dug = [this](glm::vec2 p) -> std::optional<float> {
        if (pits_.holes().empty() || !pits_.open(dig::blockOf(p))) return std::nullopt;
        return pits_.height(p);
    };
}

std::optional<dig::Hole> Digging::blast(glm::vec3 at, float kg) {
    const glm::vec2 p(at.x, at.z);
    const float base = ground_.height(p);
    if (base < -50 || full()) return std::nullopt;
    const float was = pits_.delta(p), size = std::cbrt(kg), above = std::max(0.0f, at.y - base - was);
    float radius = 1.5f * size;
    if (above > radius * 0.8f + 0.3f) return std::nullopt;    // up in the air, or on a floor of a building
    radius *= 1 - 0.5f * above / (radius * 0.8f + 0.3f);
    if (radius < 0.75f) return std::nullopt;
    float depth = 0.37f * radius;
    if (was < -0.1f) depth = std::min(depth * 0.7f - was, std::max(-was, 6.5f));       // deeper every time
    const auto h = hole(p, std::max(radius, depth * 1.7f), depth);
    if (h && was > -0.1f) throwOut(*h);
    return h;
}

void Digging::throwOut(const dig::Hole& h) {
    // On a road or a yard its broken crust, on open ground lumps of earth.
    const auto under = ground_.slabsIn(h.at - 0.01f, h.at + 0.01f);
    const Object* top = nullptr;
    for (ObjectId id : under) if (const Object* o = physics_.get(id); o && (!top || o->curr.pos.y + o->desc.size.y * 0.5f > top->curr.pos.y + top->desc.size.y * 0.5f)) top = o;
    const bool crust = top && top->desc.surface != static_cast<int>(Surface::Wild) && top->desc.surface != static_cast<int>(Surface::Dirt);
    const int n = std::min(18, 5 + static_cast<int>(h.radius * 2.2f));
    uint32_t dice = static_cast<uint32_t>(pits_.holes().size()) * 7919u + 17;
    auto random = [&] { dice = dice * 1664525u + 1013904223u; return static_cast<float>(dice >> 8) / 16777216.0f; };
    for (int i = 0; i < n && !physics_.crowded(); ++i) {
        const float a = 6.2831853f * (static_cast<float>(i) + random()) / static_cast<float>(n), r = h.radius * (0.95f + 0.35f * random()), wide = 0.22f + 0.42f * random() * std::min(1.5f, h.radius / 3);
        const glm::vec2 way(std::cos(a), std::sin(a)), p = h.at + way * r;
        if (ground_.kept(p) || ground_.height(p) < -50) continue;
        ObjectDesc o;
        o.name = crust ? "Piece of the road" : "Lump of earth";
        o.shape = crust ? ShapeKind::Box : ShapeKind::Rock;
        o.size = crust ? glm::vec3(wide, 0.07f + 0.06f * random(), wide * (0.6f + 0.6f * random())) : glm::vec3(wide * 0.8f);
        o.mat = crust ? MaterialId::Concrete : MaterialId::Stone;
        o.surface = crust ? top->desc.surface : static_cast<int>(Surface::Dirt);
        o.tint = crust ? top->desc.tint * 0.75f : glm::vec3(0.65f, 0.55f, 0.45f);
        o.at = {{p.x, pits_.height(p) + 0.35f + 0.5f * random(), p.y}, glm::angleAxis(6.28f * random(), glm::normalize(glm::vec3(random() - 0.5f, 0.4f, random() - 0.5f)))};
        const ObjectId id = physics_.add(o, true);
        if (id == kNoObject) continue;
        const float v = 1.5f + 3.0f * random();
        physics_.bodies().SetLinearAndAngularVelocity(physics_.get(id)->body, {way.x * v, 2.0f + 3.0f * random(), way.y * v}, {3 * random(), 0, 3 * random()});
    }
}

std::optional<dig::Hole> Digging::hole(glm::vec2 at, float radius, float depth) {
    if (full()) return std::nullopt;
    const dig::Hole h{at, radius, depth};
    // Is there anything to dig, or is all of it under buildings and water?
    int free = 0;
    for (int j = -2; j <= 2; ++j) for (int i = -2; i <= 2; ++i) if (const glm::vec2 p = at + radius * 0.4f * glm::vec2(i, j); i * i + j * j < 6 && ground_.height(p) > -50 && !ground_.kept(p)) ++free;
    if (free < 3) return std::nullopt;
    ObjectDesc o;
    o.name = "Crater";
    o.shape = ShapeKind::Land;
    o.cell = dig::kMark;
    o.mat = MaterialId::Stone;
    o.dynamic = false;
    o.size = {radius, depth, radius};
    o.at.pos = {at.x, ground_.height(at) - depth - 2, at.y};
    const ObjectId mark = physics_.add(o);
    if (mark == kNoObject) return std::nullopt;
    pits_.add(h);
    cut(h, mark);
    return h;
}

void Digging::cut(const dig::Hole& h, ObjectId mark) {
    const auto [a, b] = dig::Pits::tiles(h);
    const glm::vec2 lo = dig::Pits::corner(a), hi = dig::Pits::corner(b + 1);
    // Take the squares out of the slabs. What is left of each is a few rectangles.
    for (ObjectId id : ground_.slabsIn(lo, hi)) {
        const Object* o = physics_.get(id);
        if (!o) continue;
        const bool turned = std::abs((glm::mat3_cast(o->curr.rot) * glm::vec3(1, 0, 0)).x) < 0.7f;
        const glm::vec2 half = (turned ? glm::vec2(o->desc.size.z, o->desc.size.x) : glm::vec2(o->desc.size.x, o->desc.size.z)) * 0.5f, mid(o->curr.pos.x, o->curr.pos.z), from = mid - half, to = mid + half;
        const glm::ivec2 first = dig::blockOf(from), last = dig::blockOf(to - 1e-3f), n = last - first + 1;
        std::vector<uint8_t> gone(static_cast<size_t>(n.x * n.y), 0);
        auto is = [&](int i, int j) -> uint8_t& { return gone[static_cast<size_t>(j * n.x + i)]; };
        int holes = 0;
        for (int j = 0; j < n.y; ++j) for (int i = 0; i < n.x; ++i) holes += is(i, j) = pits_.open(first + glm::ivec2(i, j));
        if (!holes) continue;
        std::vector<glm::vec4> left;
        for (int j = 0; j < n.y; ++j) for (int i = 0; i < n.x; ++i) if (!is(i, j)) {
            int e = i, d = j + 1;
            while (e < n.x && !is(e, j)) ++e;
            for (bool same = true; d < n.y && same; d += same) for (int x = i; x < e; ++x) same &= !is(x, d);
            for (int z = j; z < d; ++z) for (int x = i; x < e; ++x) is(x, z) = 1;
            const glm::vec2 u = glm::max(from, dig::kLo + dig::kBlock * glm::vec2(first + glm::ivec2(i, j))), v = glm::min(to, dig::kLo + dig::kBlock * glm::vec2(first + glm::ivec2(e, d)));
            if (v.x - u.x > 0.01f && v.y - u.y > 0.01f) left.push_back({u, v});
        }
        physics_.punch(id, left);
    }
    // The hills lose whole squares.
    for (int k : land::kHills) {
        const land::Grid& g = land::grid(k);
        if (hills_[static_cast<size_t>(k)] == kNoObject || g.lo.x > hi.x || g.lo.y > hi.y || g.lo.x + g.step * static_cast<float>(g.w - 1) < lo.x || g.lo.y + g.step * static_cast<float>(g.h - 1) < lo.y) continue;
        std::vector<uint8_t> skip = g.skip;
        for (int j = 0; j + 1 < g.h; ++j) for (int i = 0; i + 1 < g.w; ++i) if (pits_.open(dig::blockOf(g.lo + g.step * (glm::vec2(i, j) + 0.5f)))) skip[static_cast<size_t>(j * (g.w - 1) + i)] = 1;
        physics_.skin(hills_[static_cast<size_t>(k)], g.triangles(skip));
    }
    for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) {
        const auto t = pits_.triangles({x, z});
        if (t.empty()) continue;
        tiles_.insert(z * 1000 + x);
        physics_.patch(z * 1000 + x, t, mark);
    }
    // Whatever stood or lay there notices.
    destruction_.undermine([&](glm::vec2 p) { return pits_.delta(p); }, [&](glm::vec2 p) { return ground_.height(p); }, h.at, h.radius * dig::kReach);
    physics_.wake({lo.x, -20, lo.y}, {hi.x, 6 + std::max(0.0f, ground_.height(h.at)), hi.y});
}
} // namespace fr
