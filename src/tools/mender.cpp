#include "tools/mender.h"
#include <algorithm>

namespace fr {
Mender::Result Mender::step(const Aim& aim, bool held) {
    beam_.reset();
    if (!held) { wait_ = 0; told_ = false; return Result::Idle; }
    const auto hit = pick(physics_, aim, kReach);
    if (!hit) return Result::Idle;
    beam_ = hit->point;
    if (--wait_ > 0) return Result::Working;
    wait_ = std::max(1, static_cast<int>(5 / speed + 0.5f));                                               // twelve parts a second
    Object& o = *physics_.get(hit->object);
    int s = destruction_.siteOf(hit->object);
    if (s < 0 && o.desc.dynamic && (o.damage > 0 || o.desc.bend != glm::vec2(0))) {       // a loose object of its own
        o.damage = 0;
        if (o.desc.bend != glm::vec2(0)) { o.desc.bend = {0, 0}; physics_.reshape(hit->object); }
        return Result::Working;
    }
    if (s < 0) s = destruction_.siteNear(hit->point, 3);
    if (s < 0) return Result::Idle;
    site_ = s;
    if (destruction_.repair(s, hit->point, 2.5f)) { told_ = false; return Result::Working; }
    if (told_) return Result::Idle;
    told_ = true;
    return Result::Done;
}
} // namespace fr
