#include "destruction/fire.h"
#include <algorithm>

namespace fr {
namespace {
glm::vec3 halfOf(const Object& o) {
    const glm::vec3 h = o.desc.size * 0.5f;
    return glm::abs(o.curr.rot * glm::vec3(h.x, 0, 0)) + glm::abs(o.curr.rot * glm::vec3(0, h.y, 0)) + glm::abs(o.curr.rot * glm::vec3(0, 0, h.z));
}
}
float Fire::ease(MaterialId m) { return m == MaterialId::Wood ? 1.0f : m == MaterialId::Plastic ? 1.3f : m == MaterialId::Rubber ? 0.5f : 0.0f; }

void Fire::heat(ObjectId id, float amount) {
    const Object* o = physics_.get(id);
    if (!o || (!o->desc.dynamic && !o->desc.structural)) return;
    if (heat_.size() <= id) { heat_.resize(physics_.objects().size() + 64, 0); soot_.resize(heat_.size(), 0); }
    if (amount < 0) {
        heat_[id] = std::max(-1.0f, heat_[id] + amount);     // wet things take longer to catch
        if (heat_[id] < 0) std::erase_if(flames_, [&](const Flame& f) { return f.id == id; });
        return;
    }
    const float e = ease(o->desc.mat);
    soot_[id] = std::min(1.0f, soot_[id] + amount * 0.10f);
    if (o->desc.blast > 0) { if ((heat_[id] += amount) > 1.5f) destruction_.hit(id, o->curr.pos, {0, 1, 0}, 1e6f); return; }
    if (o->desc.mat == MaterialId::Glass) { if ((heat_[id] += amount) > 2) { heat_[id] = 0; destruction_.hit(id, o->curr.pos, {0, 0, 1}, 4000, 0.2f); } return; }
    if (e <= 0 || burns(id)) return;
    if ((heat_[id] += amount * e) >= 1) ignite(id);
}
void Fire::heatAround(glm::vec3 at, float reach, float amount) {
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const Object& o = physics_.objects()[i];
        if (!o.alive || (ease(o.desc.mat) <= 0 && o.desc.blast <= 0)) continue;
        const float d = glm::length(glm::max(glm::abs(o.curr.pos - at) - halfOf(o), glm::vec3(0)));
        if (d < reach) heat(i, amount * (1 - d / reach));
    }
}
void Fire::ignite(ObjectId id) {
    if (flames_.size() >= static_cast<size_t>(kMost)) { heat_[id] = 0.95f; return; }
    const Object& o = *physics_.get(id);
    const float volume = o.mass / material(o.desc.mat).density;
    flames_.push_back({id, 0, std::clamp(8.0f + 28.0f * std::cbrt(volume), 8.0f, 36.0f), o.curr.pos});
}

// Flames reach further up than sideways, and hardly down.
void Fire::spread(const Flame& f) {
    const Object* o = physics_.get(f.id);
    if (!o) return;
    const glm::vec3 c = o->curr.pos, h = halfOf(*o);
    const float strong = std::min(1.0f, f.age * 0.5f);
    std::vector<std::pair<ObjectId, float>> warm;
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const Object& q = physics_.objects()[i];
        if (!q.alive || i == f.id || (!q.desc.dynamic && !q.desc.structural)) continue;
        const glm::vec3 v = q.curr.pos - c, gap = glm::abs(v) - h - halfOf(q);
        const float up = v.y > 0 ? 1.7f : 0.35f, side = 0.55f;
        if (gap.x > side || gap.z > side || gap.y > up) continue;
        const float near = 1 - std::max({gap.x / side, gap.z / side, gap.y / up, 0.0f});
        warm.push_back({i, (v.y > h.y * 0.5f ? 0.34f : 0.18f) * near * strong});
    }
    for (auto& [i, w] : warm) heat(i, w);
}

void Fire::step() {
    ++tick_;
    // First let go of what was broken or taken away since the last step: its number may be used again. The fire jumps to the pieces.
    for (Flame& f : flames_) {
        Object* o = physics_.get(f.id);
        if (o && ease(o->desc.mat) > 0) { f.at = o->curr.pos; continue; }
        f.dead = true;
    }
    std::vector<glm::vec3> lost;
    for (const Flame& f : flames_) if (f.dead) { lost.push_back(f.at); if (f.id < heat_.size()) heat_[f.id] = soot_[f.id] = 0; }
    std::erase_if(flames_, [](const Flame& f) { return f.dead; });
    if (lost.size() > 6) lost.resize(6);
    for (glm::vec3 at : lost) heatAround(at, 1.2f, 0.9f);

    for (Flame& f : flames_) {
        f.age += Physics::kStep;
        soot_[f.id] = std::max(soot_[f.id], std::min(1.0f, f.age / (f.life * 0.5f)));
    }
    std::vector<ObjectId> done;
    for (const Flame& f : flames_) if (f.age >= f.life) done.push_back(f.id);
    if (done.size() > 4) done.resize(4);                     // a few a step, so that a big fire does not stall the game
    for (ObjectId id : done) {
        std::erase_if(flames_, [&](const Flame& f) { return f.id == id; });
        heat_[id] = soot_[id] = 0;
        destruction_.burnUp(id);
    }
    const std::vector<Flame> now = flames_;                  // spreading adds to the list
    for (size_t i = static_cast<size_t>(tick_ % 30); i < now.size(); i += 30) spread(now[i]);
    if (tick_ % 60 == 0) for (float& h : heat_) h = h > 0 ? h * 0.9f : std::min(0.0f, h + 0.1f);
    if (tick_ % 60 == 30) for (size_t i = 0; i < soot_.size() && i < physics_.objects().size(); ++i) if (!physics_.objects()[i].alive) soot_[i] = heat_[i] = 0;
}
} // namespace fr
