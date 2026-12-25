#pragma once
// A challenge that is being done: counts what has fallen, keeps the clock, and decides when it is won or lost.
#include "game/career.h"
#include <algorithm>

namespace fr {
class Work {
public:
    enum class State { Idle, Ready, Running, Settling, Won, Lost };   // Ready: the clock waits for the first move
    void begin(const Challenge& c, Destruction& d);           // the map has just been rebuilt
    bool reached() const { return active() && done_ >= challenge_->target; }
    void leave() { state_ = State::Idle; challenge_ = nullptr; }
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
    const Challenge* challenge() const { return challenge_; }
    bool allows(Tool t) const { return !active() || (challenge_->tools & bit(t)); }
    int charges() const { return charges_; }     // allowed in all
    int used() const { return used_; }
    int done() const { return done_; }           // percent, parts or metres
    float time() const { return time_; }
    int stars() const;                           // as things are now
    bool meets(const Extra& e) const;
    bool target(size_t site) const { return site < part_.size() && part_[site] == 1; }
    const std::string& why() const { return why_; }                   // when lost

private:
    void lose(std::string why) { state_ = State::Lost; why_ = std::move(why); }
    const Challenge* challenge_ = nullptr;
    Destruction* d_ = nullptr;
    State state_ = State::Idle;
    std::vector<int> part_;                      // per building: 1 = the target
    int charges_ = 0, used_ = 0, done_ = 0, last_ = -1;
    float time_ = 0, still_ = 0, settle_ = 0;    // seconds: since the first move, since anything changed, since the goal was met
    std::string why_;
    ObjectId flying_ = kNoObject;
    glm::vec3 from_{0};
    float thrown_ = 0, longest_ = 0;
    int air_ = 0;
};
} // namespace fr
