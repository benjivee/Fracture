#include "game/work.h"
#include <algorithm>
#include <string_view>

namespace fr {
void Work::begin(const Job& j, const Kit& k, Destruction& d) {
    *this = Work{};
    job_ = &j;
    d_ = &d;
    state_ = State::Ready;
    charges_ = j.charges ? std::min(j.charges + k.extraCharges, Breaker::kMaxCharges) : 0;
    if (j.id == std::string_view("pumps") || j.id == std::string_view("single")) charges_ = 1;         // the whole point of these two
    const auto& sites = d.sites();
    part_.assign(sites.size(), 0);
    for (size_t i = 0; i < sites.size(); ++i) {
        if (!sites[i].planned || sites[i].small) continue;
        if (j.site && std::string_view(sites[i].name).starts_with(j.site)) part_[i] = 1;
        else if (j.keep && sites[i].name == j.keep) part_[i] = 2;
    }
    if (j.goal == Goal::Restore) for (size_t i = 0; i < part_.size(); ++i) if (part_[i] == 1) d.raze(static_cast<int>(i), 0.5f);
}

bool Work::meets(const Extra& e) const {
    switch (e.kind) {
    case Extra::Time: return time_ <= static_cast<float>(e.value);
    case Extra::Charges: return used_ <= e.value;
    case Extra::Keep: return kept_ >= e.value;
    case Extra::More: case Extra::Score: return done_ >= e.value;
    }
    return false;
}
void Work::threw(ObjectId id, glm::vec3 from) {
    if (!active() || job_->goal != Goal::Throw) return;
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
int Work::stars() const { return done_ < job_->target ? 0 : 1 + meets(job_->second) + meets(job_->third); }

void Work::step(const Seen& s, const std::vector<int>& whole) {
    if (!active() || whole.size() < part_.size()) return;
    if (state_ == State::Ready && s.acted) state_ = State::Running;
    if (state_ == State::Running) time_ += s.dt;
    used_ = s.placed;
    const auto& sites = d_->sites();
    int planned = 0, left = 0, guard = 0, guardLeft = 0, lost = 0;
    for (size_t i = 0; i < part_.size(); ++i) {
        if (!sites[i].planned || sites[i].small) continue;
        lost += sites[i].planned - whole[i];
        if (part_[i] == 1) { planned += sites[i].planned; left += whole[i]; }
        if (part_[i] == 2) { guard += sites[i].planned; guardLeft += whole[i]; }
    }
    if (guard) kept_ = guardLeft * 100 / guard;
    switch (job_->goal) {
    case Goal::Wreck: done_ = planned ? (planned - left) * 100 / planned : 0; break;
    case Goal::Restore: done_ = planned ? left * 100 / planned : 0; break;
    case Goal::Count: done_ = lost; break;
    case Goal::Throw: done_ = std::max(done_, static_cast<int>(longest_)); break;
    }
    if (state_ == State::Ready) return;
    still_ = lost == last_ && s.waiting == 0 ? still_ + s.dt : 0;
    last_ = lost;

    if (job_->keep && kept_ < job_->keepShare) { lose(std::string("Too much of the ") + job_->keep + " is gone"); return; }
    const bool contest = job_->goal == Goal::Count || job_->goal == Goal::Throw;     // these go on for a better score
    if (state_ == State::Running) {
        const bool late = job_->seconds && time_ >= static_cast<float>(job_->seconds);
        if (contest ? late || (job_->goal == Goal::Count && job_->charges == 1 && s.placed && still_ > 1) : done_ >= job_->target) { state_ = State::Settling; settle_ = 0; }
        else if (late) lose("Out of time");
        else if (!contest && charges_ && s.placed >= charges_ && still_ > 7 && !(job_->tools & (bit(Tool::Hammer) | bit(Tool::Cutter)))) lose("Out of charges");
        return;
    }
    // What is falling may finish falling: it can still earn a star, or cost one. What stands on its own feet is not waited for.
    settle_ += s.dt;
    // Another star may ask for more than the goal. Then the player may go on until nothing has happened for a while.
    auto further = [&](const Extra& e) { return e.kind == Extra::More && !meets(e); };
    more_ = !contest && (further(job_->second) || further(job_->third)) && (charges_ == 0 || used_ < charges_ || s.waiting > 0);
    if (more_ && still_ < kCarryOn) return;
    const bool enough = job_->goal == Goal::Restore || (settle_ > 3 && still_ > 2.5f) || settle_ > 20;
    if (!enough) return;
    if (done_ >= job_->target) state_ = State::Won;
    else lose(job_->goal == Goal::Throw ? "Not far enough" : "Not enough came down");
}
} // namespace fr
