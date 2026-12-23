#include "tools/builder.h"
#include <algorithm>
#include <cmath>

namespace fr {
std::optional<Builder::Ghost> Builder::ghost(const Aim& aim, MaterialId m, glm::vec3 feet) const {
    const auto hit = pick(physics_, aim, kReach);
    if (!hit) return std::nullopt;
    const Object& on = physics_.objects()[hit->object];
    // Columns stand 2 m apart, so beams, floors and walls of 2 m fit between their middles.
    static constexpr glm::vec3 sizes[] = {{0.30f, 2.4f, 0.30f}, {2.0f, 0.26f, 0.20f}, {2.0f, 0.18f, 2.0f}, {2.0f, 1.2f, 0.16f}};
    Ghost g;
    ObjectDesc& d = g.desc;
    d.name = kNames[piece];
    d.mat = m;
    d.tint = material(m).tint;
    glm::vec3 s = sizes[piece];
    if (turned) std::swap(s.x, s.z);
    d.size = s;
    if (m == MaterialId::Steel && (piece == Column || piece == Beam)) {
        d.fill = 0.25f;
        d.profile = true;
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        d.tint = {0.62f, 0.13f, 0.06f};
    } else if (m == MaterialId::Steel) { d.fill = 0.15f; d.surface = static_cast<int>(Surface::PaintedMetal); }

    // Which face was hit?
    glm::vec3 n(0, 1, 0);
    if (on.desc.shape == ShapeKind::Box) {
        const glm::vec3 q = glm::inverse(on.curr.rot) * (hit->point - on.curr.pos), gap = glm::abs(glm::abs(q) - on.desc.size * 0.5f);
        const int k = gap.x < gap.y && gap.x < gap.z ? 0 : gap.y < gap.z ? 1 : 2;
        glm::vec3 e(0);
        e[k] = std::copysign(1.0f, q[k]);
        n = on.curr.rot * e;
    }
    auto snap = [](float v, float step) { return std::round(v / step) * step; };
    glm::vec3 at;
    if (std::abs(n.y) > 0.7f) {
        at = {snap(hit->point.x, 0.5f), hit->point.y + std::copysign(s.y * 0.5f, n.y), snap(hit->point.z, 0.5f)};
    } else {
        const int k = std::abs(n.x) > 0.7f ? 0 : 2, u = 2 - k;
        at[k] = hit->point[k] + std::copysign(s[k] * 0.5f, n[k]);
        at[u] = snap(hit->point[u], 0.5f);
        at.y = on.curr.pos.y - on.desc.size.y * 0.5f + s.y * 0.5f;                       // level with the foot of what it leans on
        if (piece == Beam || piece == Floor) at.y = on.curr.pos.y + on.desc.size.y * 0.5f - s.y * 0.5f;   // or with its top
    }
    const bool scenery = !on.desc.dynamic && !on.desc.structural;
    g.onGround = scenery && n.y > 0.7f && on.desc.belt == glm::vec3(0);
    if (g.onGround) at.y += 0.04f;                           // its footing shows a little
    d.at.pos = at;
    const glm::vec3 half = s * 0.5f, gap = glm::max(glm::abs(feet + glm::vec3(0, 0.9f, 0) - at) - half - glm::vec3(0.3f, 0.9f, 0.3f), glm::vec3(0));
    if (on.desc.dynamic) g.problem = "Loose things cannot hold it";
    else if (gap == glm::vec3(0)) g.problem = "You are standing in the way";
    else if (!destruction_.fits(d)) g.problem = "Something is in the way";
    else if (!g.onGround && !destruction_.touches(d)) g.problem = "Nothing here to fix it to";
    return g;
}
} // namespace fr
