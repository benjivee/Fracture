#include "game/meadow.h"
#include "materials/materials.h"
#include "physics/land.h"
#include <algorithm>
#include <cmath>

namespace fr {
std::vector<glm::vec2> meadow(const std::vector<Object>& world) {
    std::vector<glm::vec2> out(static_cast<size_t>(kMeadow.x * kMeadow.y), {-9.0f, 0.0f});
    for (int k : land::kHills) {
        const land::Grid& g = land::grid(k);
        const glm::ivec2 a = glm::max(glm::ivec2(glm::ceil(g.lo - climate::kLo - 0.5f)), 0), b = glm::min(glm::ivec2(glm::floor(g.lo + g.step * glm::vec2(g.w - 1, g.h - 1) - climate::kLo - 0.5f)), kMeadow - 1);
        for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) out[static_cast<size_t>(z * kMeadow.x + x)] = {g.height(climate::kLo + glm::vec2(x, z) + 0.5f), 0.5f};
    }
    // First the floors that lie flat, from the lowest to the highest, then all that stands or lies on them.
    struct Cover { float bottom, top; glm::vec2 lo, hi; bool floor; float grows; };
    std::vector<Cover> covers;
    for (const Object& o : world) {
        if (!o.alive || o.desc.shape == ShapeKind::Land || o.desc.inside) continue;
        const glm::mat3 m = glm::mat3_cast(o.curr.rot);
        glm::vec3 half(0);
        for (int i = 0; i < 3; ++i) half += glm::abs(m[i]) * o.desc.size[i] * 0.5f;
        const glm::vec3 lo = o.curr.pos - half, hi = o.curr.pos + half;
        const bool floor = !o.desc.dynamic && std::abs(m[1].y) > 0.999f && hi.y < 0.7f && std::min(half.x, half.z) > 0.9f;
        if (!floor && (std::max(half.x, half.z) < 0.25f || half.y > 60)) continue;
        const bool wild = o.desc.surface == static_cast<int>(Surface::Wild);
        covers.push_back({lo.y, hi.y, {lo.x, lo.z}, {hi.x, hi.z}, floor, !wild ? 0.0f : o.desc.tint.z > 0.5f ? 1.0f : 0.5f});
    }
    std::stable_sort(covers.begin(), covers.end(), [](const Cover& a, const Cover& b) { return a.floor != b.floor ? a.floor : a.floor && a.top < b.top; });
    for (const Cover& c : covers) {
        const float room = c.grows > 0 ? 0.0f : 0.18f;          // blades lean over a little
        const glm::ivec2 a = glm::max(glm::ivec2(glm::floor(c.lo - climate::kLo - room)), 0), b = glm::min(glm::ivec2(glm::ceil(c.hi - climate::kLo + room)) - 1, kMeadow - 1);
        for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) {
            glm::vec2& p = out[static_cast<size_t>(z * kMeadow.x + x)];
            if (c.floor) {
                const glm::vec2 mid = climate::kLo + glm::vec2(x, z) + 0.5f;
                const bool in = mid.x > c.lo.x && mid.y > c.lo.y && mid.x < c.hi.x && mid.y < c.hi.y;
                if (c.top + 0.02f > p.x) { if (in) p = {c.top, c.grows}; else if (c.grows == 0 && c.top > p.x - 0.02f && c.top < p.x + 0.4f) p.y = 0; }
            } else if (c.top > p.x + 0.06f && c.bottom < p.x + 0.4f) p.y = 0;
        }
    }
    return out;
}
} // namespace fr
