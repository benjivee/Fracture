#include "tools/breaker.h"
#include <algorithm>

namespace fr {
std::optional<RayHit> Breaker::look(Tool t, const Aim& aim) const {
    if (t != Tool::Hammer && t != Tool::Charges && t != Tool::Cutter) return std::nullopt;
    auto hit = pick(physics_, aim, t == Tool::Hammer ? kReach : t == Tool::Charges ? kPlaceReach : kCutReach);
    if (hit && t == Tool::Cutter) {
        const ObjectDesc& d = physics_.objects()[hit->object].desc;
        if (!d.dynamic && !d.structural) return std::nullopt;
    }
    return hit;
}

void Breaker::press(Tool t, const Aim& aim) {
    if (t == Tool::Hammer && swing_ <= 0) { swing_ = kSwing; struck_ = false; }
    if (t == Tool::Charges)                                      // a charge that is already there comes off again
        if (auto hit = look(t, aim))
            for (size_t i = 0; i < charges_.size(); ++i)
                if (const Object* o = physics_.get(charges_[i].on); o && glm::distance(o->curr.pos + o->curr.rot * charges_[i].at, hit->point) < 0.22f) {
                    charges_.erase(charges_.begin() + static_cast<long>(i));
                    --placed_;
                    return;
                }
    if (t == Tool::Charges && static_cast<int>(charges_.size()) < limit && placed_ < budget)
        if (auto hit = look(t, aim)) {
            const Object& o = *physics_.get(hit->object);
            const glm::quat inv = glm::inverse(o.curr.rot);
            charges_.push_back({hit->object, inv * (hit->point - o.curr.pos), inv * -aim.dir, chargeSize});
            ++placed_;
        }
}

void Breaker::step(Tool t, const Aim& aim, bool held) {
    const float dt = Physics::kStep;
    if (swing_ > 0) {
        swing_ = std::max(0.0f, swing_ - dt);
        if (!struck_ && swing_ < kSwing * 0.55f) {               // the head arrives part way through the swing
            struck_ = true;
            if (auto hit = look(Tool::Hammer, aim)) destruction_.hit(hit->object, hit->point, aim.dir, 3800.0f * hammerForce, 3.5f * std::sqrt(hammerForce));
        }
    }
    spark_.reset();
    const auto hit = t == Tool::Cutter && held ? look(t, aim) : std::nullopt;
    if (!hit || hit->object != cutOn_) { cut_ = 0; cutOn_ = hit ? hit->object : kNoObject; }
    if (hit) {
        spark_ = hit->point;
        cut_ += dt;
        if (cut_ * cutSpeed >= kCutTime) { destruction_.cut(hit->object, hit->point); cut_ = 0; }
    }
    for (auto& [left, c] : fuse_) left -= dt;
    for (size_t i = 0; i < fuse_.size();) {
        if (fuse_[i].first > 0) { ++i; continue; }
        const Charge c = fuse_[i].second;
        fuse_.erase(fuse_.begin() + static_cast<long>(i));
        destruction_.explode(c.at, c.kg);
    }
    // A charge whose support broke away falls off with it: move it to whatever is there now, or drop it.
    std::erase_if(charges_, [&](Charge& c) { return !physics_.get(c.on); });
}

int Breaker::detonate() {
    const int n = static_cast<int>(charges_.size());
    float wait = 0;
    for (Charge c : charges_) {
        const Object* o = physics_.get(c.on);
        if (!o) continue;
        c.at = o->curr.pos + o->curr.rot * (c.at + c.normal * 0.05f);   // from here on, a place in the world
        fuse_.push_back({wait, c});
        wait += fuseGap;                                           // one after the other looks better and spreads the work
    }
    charges_.clear();
    return n;
}

void Breaker::clear() { charges_.clear(); fuse_.clear(); swing_ = cut_ = 0; placed_ = 0; struck_ = true; cutOn_ = kNoObject; spark_.reset(); }
} // namespace fr
