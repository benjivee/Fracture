#pragma once
// A job that is being done: counts what has fallen, keeps the clock, and decides when it is won or lost.
#include "game/career.h"
#include <algorithm>

namespace fr {
class Work {
public:
    enum class State { Idle, Ready, Running, Settling, Won, Lost };   // Ready: the clock waits for the first move
    void begin(const Job& j, const Kit& k, Destruction& d);           // the map has just been rebuilt
    void hand() { if (state_ == State::Running && done_ >= job_->target) state_ = State::Settling, still_ = kCarryOn; else if (more_) still_ = kCarryOn; }   // the player has had enough
    bool reached() const { return active() && done_ >= job_->target; }
    void leave() { state_ = State::Idle; job_ = nullptr; }
    struct Seen {                                // what the game knows about the last step
        float dt = 0;
        bool acted = false;                      // a tool was used, or a machine started
        int placed = 0;                          // charges placed so far
        int waiting = 0;                         // charges placed or burning that have not gone off
    };
    void step(const Seen& s, const std::vector<int>& whole);          // whole: parts left of every building

    void threw(ObjectId id, glm::vec3 from);                          // something left the gravity gun
    void fly(Physics& p);                                       // every physics step: follows a thrown car until it is down
    bool flying() const { return flying_ != kNoObject; }
    float thrown() const { return thrown_; }                          // metres, of the last throw

    bool active() const { return state_ == State::Ready || state_ == State::Running || state_ == State::Settling; }
    State state() const { return state_; }
    const Job* job() const { return job_; }
    bool allows(Tool t) const { return !active() || (job_->tools & bit(t)); }
    int charges() const { return charges_; }     // allowed in all
    int used() const { return used_; }
    int done() const { return done_; }           // percent, parts or metres
    int kept() const { return kept_; }           // percent of the building that must survive
    float time() const { return time_; }
    float ending() const { return state_ == State::Settling && more_ ? std::max(0.0f, kCarryOn - still_) : 0; }   // seconds left to go for another star
    int stars() const;                           // as things are now
    bool meets(const Extra& e) const;
    bool target(size_t site) const { return site < part_.size() && part_[site] == 1; }
    bool guarded(size_t site) const { return site < part_.size() && part_[site] == 2; }
    const std::string& why() const { return why_; }                   // when lost

private:
    static constexpr float kCarryOn = 15;
    bool more_ = false;                          // the goal is met, and there is still a star to be had by going on
    void lose(std::string why) { state_ = State::Lost; why_ = std::move(why); }
    const Job* job_ = nullptr;
    Destruction* d_ = nullptr;
    State state_ = State::Idle;
    std::vector<int> part_;                      // per building: 1 = the target, 2 = keep it, 0 = neither
    std::vector<int> start_;
    int charges_ = 0, used_ = 0, done_ = 0, kept_ = 100, last_ = -1;
    float time_ = 0, still_ = 0, settle_ = 0;    // seconds: since the first move, since anything changed, since the goal was met
    std::string why_;
    ObjectId flying_ = kNoObject;
    glm::vec3 from_{0};
    float thrown_ = 0, longest_ = 0;
    int air_ = 0;
};
} // namespace fr
