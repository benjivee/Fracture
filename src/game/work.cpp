#include "game/work.h"
#include <algorithm>
#include <string_view>

namespace fr {
void Work::begin(const Challenge& c, Destruction& d) {
    *this = Work{};
    challenge_ = &c;
    d_ = &d;
    state_ = State::Ready;
    charges_ = c.charges;
    const auto& sites = d.sites();
    part_.assign(sites.size(), 0);
    for (size_t i = 0; i < sites.size(); ++i) {
        if (sites[i].planned && !sites[i].small && c.site && sites[i].name == c.site) part_[i] = 1;
    }
    if (c.goal == Goal::Restore) for (size_t i = 0; i < part_.size(); ++i) if (part_[i] == 1) d.raze(static_cast<int>(i), 0.5f);
}

bool Work::meets(const Extra& e) const {
    return e.kind == Extra::Time ? time_ <= static_cast<float>(e.value) : done_ >= e.value;
}
void Work::threw(ObjectId id, glm::vec3 from) {
    if (!active() || challenge_->goal != Goal::Throw) return;
    const int s = d_->siteOf(id);
    if (s < 0 || d_->sites()[static_cast<size_t>(s)].name != "Cars") return;
    flying_ = id;
    from_ = from;
    air_ = 0;
    thrown_ = 0;
}
void Work::fly(Physics& p) {
    if (flying_ == kNoObject) return;
    const Object* o = p.get(flying_);
    // Measured where it comes down: at the first touch of the ground, not where it slides or rolls to.
    if (o) {
        const float far = glm::length(glm::vec2(o->curr.pos.x - from_.x, o->curr.pos.z - from_.z));
        thrown_ = std::max(thrown_, far);
        const bool down = ++air_ > 12 && (o->curr.pos.y < 1.3f || glm::distance(o->curr.pos, o->prev.pos) < 0.02f);
        if (!down && air_ < 600) return;
    }
    longest_ = std::max(longest_, thrown_);
    flying_ = kNoObject;
}
int Work::stars() const { return done_ < challenge_->target ? 0 : 1 + meets(challenge_->second) + meets(challenge_->third); }

void Work::step(const Seen& s, const std::vector<int>& whole) {
    if (!active() || whole.size() < part_.size()) return;
    if (state_ == State::Ready && s.acted) state_ = State::Running;
    if (state_ == State::Running) time_ += s.dt;
    used_ = s.placed;
    const auto& sites = d_->sites();
    int planned = 0, left = 0, lost = 0;
    for (size_t i = 0; i < part_.size(); ++i) {
        if (!sites[i].planned || sites[i].small) continue;
        lost += sites[i].planned - whole[i];
        if (part_[i] == 1) { planned += sites[i].planned; left += whole[i]; }
    }
    switch (challenge_->goal) {
    case Goal::Restore: done_ = planned ? left * 100 / planned : 0; break;
    case Goal::Count: done_ = lost; break;
    case Goal::Throw: done_ = std::max(done_, static_cast<int>(longest_)); break;
    }
    if (state_ == State::Ready) return;
    still_ = lost == last_ && s.waiting == 0 ? still_ + s.dt : 0;
    last_ = lost;

    const bool contest = challenge_->goal == Goal::Count || challenge_->goal == Goal::Throw;     // these go on for a better score
    if (state_ == State::Running) {
        const bool late = challenge_->seconds && time_ >= static_cast<float>(challenge_->seconds);
        if (contest ? late || (challenge_->goal == Goal::Count && challenge_->charges == 1 && s.placed && still_ > 1) : done_ >= challenge_->target) { state_ = State::Settling; settle_ = 0; }
        else if (late) lose("Out of time");
        return;
    }
    // What is falling may finish falling: it can still earn a star, or cost one. What stands on its own feet is not waited for.
    settle_ += s.dt;
    const bool enough = challenge_->goal == Goal::Restore || (settle_ > 3 && still_ > 2.5f) || settle_ > 20;
    if (!enough) return;
    if (done_ >= challenge_->target) state_ = State::Won;
    else lose(challenge_->goal == Goal::Throw ? "Not far enough" : "Not enough came down");
}
} // namespace fr
