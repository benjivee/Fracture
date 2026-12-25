#include "physics/dig.h"
#include "physics/land.h"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace fr::dig {
namespace {
constexpr glm::ivec2 kGrid{89, 67};                          // squares of 12 metres
constexpr float kNone = -100;
int square(glm::ivec2 s) { return std::clamp(s.y, 0, kGrid.y - 1) * kGrid.x + std::clamp(s.x, 0, kGrid.x - 1); }
glm::ivec2 squareOf(glm::vec2 p) { return glm::ivec2(glm::floor((p - kLo) / kTile)); }
float hash(int x, int z) { uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return static_cast<float>((n ^ (n >> 16)) & 0xffff) / 65535.0f; }
float noise(glm::vec2 p) {
    const glm::ivec2 i(glm::floor(p));
    glm::vec2 f = p - glm::vec2(i);
    f = f * f * (3.0f - 2.0f * f);
    return glm::mix(glm::mix(hash(i.x, i.y), hash(i.x + 1, i.y), f.x), glm::mix(hash(i.x, i.y + 1), hash(i.x + 1, i.y + 1), f.x), f.y);
}
// The place in a hole, 0 in the middle and 1 at its edge, which is not quite round.
float out(const Hole& h, glm::vec2 p) { return glm::distance(p, h.at) / (h.radius * (0.84f + 0.20f * noise(p * (1.6f / std::max(1.0f, h.radius * 0.6f)) + h.at) + 0.12f * noise(p * 1.7f + h.at.y))); }
}

void Ground::read(const std::vector<Object>& world) {
    slabs_.clear();
    kept_.clear();
    ids_.clear();
    indexed_ = 0;
    for (ObjectId i = 0; i < world.size(); ++i) {
        const Object& o = world[i];
        if (!o.alive || o.desc.dynamic || o.desc.shape != ShapeKind::Box) continue;
        const glm::vec3 m = glm::abs(glm::mat3_cast(o.curr.rot) * glm::vec3(1, 0, 0));
        const glm::vec3 half = (m.x > 0.7f ? o.desc.size : glm::vec3(o.desc.size.z, o.desc.size.y, o.desc.size.x)) * 0.5f, lo = o.curr.pos - half, hi = o.curr.pos + half;
        const Slab s{{lo.x, lo.z}, {hi.x, hi.z}, hi.y, i};
        const bool field = std::min(half.x, half.z) > 10 && half.y > 0.4f && std::abs(hi.y) < 0.15f;          // what lies under a whole district
        if (!o.desc.structural && (field || std::string_view(o.desc.name) == "Ground")) { slabs_.push_back(s); ids_.insert(i); continue; }
        // What reaches into the ground keeps the ground under it. Small footings, of a lamp or a tree, do not.
        if (lo.y < 0.05f && hi.y > -0.4f && std::max(half.x, half.z) > 1.4f && half.y < 60) kept_.push_back({s.lo - 0.25f, s.hi + 0.25f, 0, i});
    }
}

void Ground::index() {
    if (indexed_ == slabs_.size() + kept_.size()) return;
    indexed_ = slabs_.size() + kept_.size();
    for (auto [from, grid] : {std::pair{&slabs_, &slabGrid_}, {&kept_, &keptGrid_}}) {
        grid->assign(static_cast<size_t>(kGrid.x * kGrid.y), {});
        for (size_t k = 0; k < from->size(); ++k) {
            const glm::ivec2 a = glm::clamp(squareOf((*from)[k].lo), glm::ivec2(0), kGrid - 1), b = glm::clamp(squareOf((*from)[k].hi), glm::ivec2(0), kGrid - 1);
            for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) (*grid)[static_cast<size_t>(square({x, z}))].push_back(static_cast<int>(k));
        }
    }
}

float Ground::height(glm::vec2 p) const {
    const_cast<Ground*>(this)->index();
    float top = kNone;
    for (int k : slabGrid_[static_cast<size_t>(square(squareOf(p)))]) {
        const Slab& s = slabs_[static_cast<size_t>(k)];
        if (p.x >= s.lo.x - 1e-3f && p.y >= s.lo.y - 1e-3f && p.x <= s.hi.x + 1e-3f && p.y <= s.hi.y + 1e-3f) top = std::max(top, s.top);
    }
    if (top > kNone) return top;
    for (int k : land::kHills) if (land::grid(k).inside(p)) return land::grid(k).height(p);
    return kNone;
}

bool Ground::kept(glm::vec2 p) const {
    const_cast<Ground*>(this)->index();
    for (int k : keptGrid_[static_cast<size_t>(square(squareOf(p)))]) {
        const Slab& s = kept_[static_cast<size_t>(k)];
        if (p.x > s.lo.x && p.y > s.lo.y && p.x < s.hi.x && p.y < s.hi.y) return true;
    }
    return false;
}

std::vector<ObjectId> Ground::slabsIn(glm::vec2 lo, glm::vec2 hi) const {
    std::vector<ObjectId> out;
    for (const Slab& s : slabs_) if (s.lo.x < hi.x && s.lo.y < hi.y && s.hi.x > lo.x && s.hi.y > lo.y) out.push_back(s.id);
    return out;
}

bool Pits::solid(glm::ivec2 b) const {
    if (b.x < 1 || b.y < 1 || b.x >= kBlocks.x - 1 || b.y >= kBlocks.y - 1) return false;
    const glm::vec2 lo = kLo + kBlock * glm::vec2(b);
    for (int j = 0; j < 3; ++j) for (int i = 0; i < 3; ++i) if (ground_.height(lo + glm::vec2(i, j) * 0.98f + 0.02f) <= kNone) return false;
    return true;
}

void Pits::add(const Hole& h) {
    holes_.push_back(h);
    const glm::ivec2 a = blockOf(h.at - h.radius * kReach * 1.1f), b = blockOf(h.at + h.radius * kReach * 1.1f);
    for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) {
        if (open({x, z}) || !solid({x, z})) continue;
        const glm::vec2 lo = kLo + kBlock * glm::vec2(x, z);
        if (out(h, glm::clamp(h.at, lo, lo + kBlock)) > kReach) continue;
        // On a hill a whole square of it goes at once, which is three of these each way.
        const glm::vec2 mid = lo + kBlock * 0.5f;
        glm::ivec2 first(x, z);
        int n = 1;
        for (int k : land::kHills) if (const land::Grid& g = land::grid(k); g.inside(mid)) {
            const glm::ivec2 s(glm::floor((mid - g.lo) / g.step));
            if (g.skip[static_cast<size_t>(s.y * (g.w - 1) + s.x)]) break;
            first = blockOf(g.lo + g.step * glm::vec2(s) + 0.5f);
            n = 3;
            break;
        }
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) open_.insert(key(first + glm::ivec2(i, j)));
    }
}

float Pits::delta(glm::vec2 p) const {
    float down = 0, up = 0;
    for (const Hole& h : holes_) {
        if (std::abs(p.x - h.at.x) > h.radius * 1.7f || std::abs(p.y - h.at.y) > h.radius * 1.7f) continue;
        const float q = out(h, p);
        if (q < 1) down = std::min(down, -(1 - q * q) * (h.depth + std::min(0.24f * h.depth, 0.45f) * (noise(p * 1.1f) - 0.5f) + std::min(0.24f * h.depth, 1.2f) * (noise(p * 0.31f) - 0.5f)));
        else if (q < kReach) { const float t = (q - 1) / (kReach - 1); up = std::max(up, std::min(0.8f, h.depth) * t * (1 - t) * (1 - t) * (0.5f + 1.0f * noise(p * 1.9f))); }
    }
    if (down == 0 && up == 0) return 0;
    if (ground_.kept(p)) return 0;
    // Beside a place without ground, such as the edge of the quay, nothing moves.
    const glm::ivec2 b = blockOf(p - 0.01f);
    for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) if (!solid(b + glm::ivec2(i, j)) && glm::all(glm::lessThanEqual(kLo + kBlock * glm::vec2(b + glm::ivec2(i, j)), p + 0.02f))) return 0;
    return down < 0 ? down : up;
}

float Pits::share(glm::vec2 p) const {
    float s = 0;
    for (const Hole& h : holes_) {
        if (std::abs(p.x - h.at.x) > h.radius * 2 || std::abs(p.y - h.at.y) > h.radius * 2) continue;
        s = std::max(s, std::clamp(0.5f + (1.45f - out(h, p)) * 1.1f, 0.0f, 1.0f));
    }
    return s > 0 && !open(blockOf(p)) ? std::min(s, 0.49f) : s;
}

std::pair<glm::ivec2, glm::ivec2> Pits::tiles(const Hole& h) {
    const float r = h.radius * kReach * 1.1f + 6;            // whole squares of a hill
    return {glm::max(squareOf(h.at - r), glm::ivec2(0)), glm::min(squareOf(h.at + r), kGrid - 1)};
}

std::vector<glm::vec3> Pits::triangles(glm::ivec2 tile) const {
    std::vector<glm::vec3> t;
    const glm::vec2 lo = corner(tile);
    std::vector<float> y(kPoints * kPoints, kNone);
    auto at = [&](int i, int j) {
        float& v = y[static_cast<size_t>(j * kPoints + i)];
        const glm::vec2 p = lo + kFine * glm::vec2(i, j);
        if (v == kNone) v = height(p);
        return glm::vec3(p.x, v, p.y);
    };
    for (int j = 0; j + 1 < kPoints; ++j) for (int i = 0; i + 1 < kPoints; ++i) {
        if (!open(blockOf(lo + kFine * (glm::vec2(i, j) + 0.5f)))) continue;
        const glm::vec3 a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
        for (glm::vec3 p : {a, c, b, b, c, d}) t.push_back(p);
    }
    return t;
}
} // namespace fr::dig
