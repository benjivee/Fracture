#include "game/water.h"
#include <algorithm>
#include <cmath>

namespace fr {
std::optional<float> Water::level(glm::vec3 at) const {
    for (const Pool& p : pools_) if (at.x > p.lo.x && at.x < p.hi.x && at.z > p.lo.y && at.z < p.hi.y && at.y > p.level - 14) return p.level;
    return std::nullopt;
}

void Water::step() {
    ++tick_;
    if (pools_.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    const float g = physics_.settings().gravity;
    for (ObjectId i : physics_.movers()) {
        const Object* o = physics_.get(i);
        if (!o || !o->desc.dynamic || !bi.IsActive(o->body)) continue;
        const auto top = level(o->curr.pos);
        if (!top) continue;
        const glm::mat3 r = glm::mat3_cast(o->curr.rot);
        const glm::vec3 h = o->desc.size * 0.5f;
        const float high = std::abs(r[0].y) * h.x + std::abs(r[1].y) * h.y + std::abs(r[2].y) * h.z;       // half its height as it lies
        const float under = *top - o->curr.pos.y + high;                                       // how deep its lowest point is
        if (under <= 0) continue;
        const float smallest = std::min({o->desc.size.x, o->desc.size.y, o->desc.size.z});
        // A closed hull pushes away all the water it takes up, anything else only what it is made of.
        const float volume = shapeVolume(o->desc.shape, o->desc.size) * (o->desc.buoy > 0 && !o->debris ? o->desc.buoy : std::min(1.0f, o->desc.fill));
        const float share = std::clamp(under / (2 * high), 0.0f, 1.0f);
        const glm::vec3 vel = toGlm(bi.GetPointVelocity(o->body, toJolt(o->curr.pos)));
        if (auto [it, fresh] = in_.try_emplace(i, tick_); fresh) {
            const float size = std::cbrt(volume) * 0.8f * std::min(1.0f, std::abs(vel.y) / 5);
            if (vel.y < -1.2f && size > 0.04f && splashes_.size() < 12) splashes_.push_back({{o->curr.pos.x, *top, o->curr.pos.z}, std::min(size, 2.0f)});
        } else it->second = tick_;
        // Long things are held up at both ends, so that they lie flat. Small ones are pushed at the middle.
        const int a = o->desc.size.x >= o->desc.size.z ? 0 : 2;
        glm::vec3 ends[4]{o->curr.pos, o->curr.pos, o->curr.pos, o->curr.pos};
        int n = 1;
        if (o->desc.size[a] > 1) {
            const glm::vec3 u = r[a] * h[a] * 0.6f, w = r[2 - a] * h[2 - a] * 0.6f;
            ends[0] += u + w; ends[1] += u - w; ends[2] -= u + w; ends[3] -= u - w;
            n = 4;
        }
        const float lift = 1000 * volume * g / static_cast<float>(n), thick = std::max(smallest, high * (n > 1 ? 0.6f : 2.0f));
        for (int k = 0; k < n; ++k) {
            const float s = n == 1 ? share : std::clamp((*top - ends[k].y) / thick + 0.5f, 0.0f, 1.0f);
            const glm::vec3 v = n == 1 ? vel : toGlm(bi.GetPointVelocity(o->body, toJolt(ends[k])));
            const float weight = o->mass / static_cast<float>(n);
            // Thick at first and thicker the faster it goes. Never more than would stop it within the step.
            const float drag = std::min(0.5f / Physics::kStep, 1.1f + 0.9f * glm::length(v) * std::min(3.0f, 700.0f * volume / std::max(o->mass, 0.1f)));
            const bool keel = o->desc.buoy > 0;                                                // a boat slips through the water: its drive has its own drag
            glm::vec3 f = -v * weight * (keel ? glm::vec3(0.12f, 3.0f, 0.12f) : glm::vec3(drag)) * s;
            f.y += lift * s;
            bi.AddForce(o->body, toJolt(f), toJolt(ends[k]));
        }
    }
    if (tick_ % 30 == 0) std::erase_if(in_, [&](const auto& e) { const Object* o = physics_.get(e.first); return !o || (e.second < tick_ - 30 && bi.IsActive(o->body)); });
    if (tick_ % 10 == 0) for (const Fire::Flame& f : std::vector<Fire::Flame>(fire_.flames())) if (depth(f.at) > 0) fire_.heat(f.id, -2);
}
} // namespace fr
