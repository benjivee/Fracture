// Nuclear bombs: how they fall, the fireball, and the wave that runs over the city.
#include "game/disasters.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep;
constexpr size_t kPerStep = 160;                             // things the wave deals with in one step at most
constexpr int kPlenty = 1500;                                // with this much in the air already, more of it turns to dust
}

bool Disasters::dropNuke(glm::vec3 from, glm::vec3 vel) {
    if (!armed()) return false;
    nukes_.push_back({from, from, vel});
    return true;
}

std::optional<glm::vec3> Disasters::fallsTo(glm::vec3 p, glm::vec3 v) const {
    const float g = std::max(physics_.settings().gravity, 2.0f);
    for (int i = 0; i < 90; ++i) {                           // a tenth of a second at a time
        const glm::vec3 to = p + v * 0.1f - glm::vec3(0, 0.005f * g, 0);
        v.y -= g * 0.1f;
        const float far = glm::distance(p, to);
        if (const auto h = physics_.raycast(p, (to - p) / std::max(far, 1e-4f), far)) return h->point;
        if (to.y < 0) return glm::vec3(to.x, 0, to.z);
        p = to;
    }
    return std::nullopt;
}

void Disasters::burst(glm::vec3 at) {
    Wave w;
    w.at = at;
    const auto& spots = physics_.spots();
    const auto& objects = physics_.objects();
    for (ObjectId i = 0; i < objects.size(); ++i) {
        const Object& o = objects[i];
        if (!o.alive || (!o.desc.dynamic && !o.desc.structural)) continue;
        if (const float d = glm::distance(spots[i].pos, at); d < kWave) w.all.push_back({d, i});
    }
    std::sort(w.all.begin(), w.all.end());
    waves_.push_back(std::move(w));
    clouds_.push_back({at, 0});
    if (at.y < 12 && at.y > -0.5f) scars_.push_back({at.x, 0, at.z});
    if (scars_.size() > 6) scars_.erase(scars_.begin());
    rest_ = 5;
    destruction_.explode(at + glm::vec3(0, 1, 0), 30, true, 48);
}

// The front of the wave moves on, and everything it has reached takes what is left of it there.
void Disasters::run(Wave& w) {
    w.reach += kWaveSpeed * dt;
    std::vector<Destruction::Blow> hit;
    const bool full = physics_.movingCount() > kPlenty;
    while (w.next < w.all.size() && w.all[w.next].first < w.reach && hit.size() < kPerStep) {
        const auto [d, id] = w.all[w.next++];
        const Object* o = physics_.get(id);
        if (!o) continue;
        const float left = kRuin / std::max(d, kFireball), dice = random();
        const bool near = d < kRuin;
        const bool gone = d < kFireball || (near && dice < 0.35f + 0.5f * (kRuin - d) / kRuin) || (near && full && o->desc.structural);
        hit.push_back({id, near ? 6.0e5f * left * left : full ? 0.0f : 6.0e4f * left * left * left * left * (0.4f + 1.2f * dice), near ? 15.0f : 12.0f * left * left * left, gone});
    }
    if (hit.size() == kPerStep) w.reach = std::min(w.reach, w.all[w.next - 1].first);      // too much at once: the wave waits for it
    if (!hit.empty()) destruction_.blow(hit, w.at);
    // Buildings further off lean away from it. Those that are weakened already go over.
    const auto& sites = destruction_.sites();
    if (tick_ % 6 == 0) for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
        const auto& s = sites[static_cast<size_t>(i)];
        if (s.small || !s.standing) continue;
        const glm::vec3 out(s.centre.x - w.at.x, 0, s.centre.z - w.at.z);
        const float d = std::max(1.0f, glm::length(out)), behind = w.reach - d;
        destruction_.sway(i, behind > 0 && behind < 40 && d < kWave ? glm::vec2(out.x, out.z) / d * std::min(0.30f, 15 / d) : glm::vec2(0));
    }
}

void Disasters::nuclear() {
    rest_ = std::max(0.0f, rest_ - dt);
    for (glm::vec3 at : destruction_.takeNuclear()) if (waves_.empty()) burst(at);
    const float g = physics_.settings().gravity;
    std::vector<glm::vec3> bangs;
    std::erase_if(nukes_, [&](Nuke& n) {
        n.prev = n.pos;
        n.vel.y -= g * dt;
        const glm::vec3 go = n.vel * dt;
        const float far = std::max(1e-4f, glm::length(go));
        if (const auto h = physics_.raycast(n.pos, go / far, far + 0.3f)) { bangs.push_back(h->point); return true; }
        n.pos += go;
        if (n.pos.y > -1.6f) return false;
        bangs.push_back({n.pos.x, -1.6f, n.pos.z});          // the sea, or the country beyond the map
        return true;
    });
    for (glm::vec3 at : bangs) burst(at);
    for (Wave& w : waves_) run(w);
    if (std::erase_if(waves_, [](const Wave& w) { return w.reach > kWave + 45 && w.next >= w.all.size(); })) {
        destruction_.still();
        if (!clouds_.empty()) fire_.heatAround(clouds_.back().at, 1.15f * kRuin, 1.5f);
    }
    for (Cloud& c : clouds_) c.age += dt;
    std::erase_if(clouds_, [](const Cloud& c) { return c.age > kCloud; });
}
} // namespace fr
