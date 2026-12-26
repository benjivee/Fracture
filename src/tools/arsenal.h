#pragma once
// Guns, thrown and dropped explosives, boosters, cables, the laser and the flamethrower.
#include "destruction/fire.h"
#include "tools/grabber.h"
#include "tools/toolbox.h"

namespace fr {
class Arsenal {
public:
    static constexpr int kMaxBoosters = 10, kMaxCables = 6, kMaxThrown = 24;
    static constexpr float kPlace = 8, kLaserReach = 70, kFlameReach = 9;
    Arsenal(Physics& p, Destruction& d, Fire& f) : physics_(p), destruction_(d), fire_(f) {}
    void clear();
    void shell(glm::vec3 from, glm::vec3 dir, float kg, float speed) { rockets_.push_back({from, dir * speed, 0, kg}); shots_.push_back(Tool::Cannon); kick_ = 1; }     // of a tank
    void setAim(glm::vec3 muzzle) { muzzle_ = muzzle; }      // where shots seem to come from

    // The use key went down. Returns what to tell the player, or nothing.
    std::string press(Tool t, const Aim& aim);
    void step(Tool t, const Aim& aim, bool held);            // one fixed physics step, before the physics
    int ignite();                                            // the boosters; returns how many
    bool reel();                                             // starts and stops the winches; true when they pull
    void dropCables() { cables_.clear(); first_.reset(); reeling_ = false; }
    void dropBoosters() { boosters_.clear(); }

    float power = 1;                                         // player setting

    struct End { ObjectId on = kNoObject; glm::vec3 at{0}; };   // a spot on an object, in its own frame, or in the world
    glm::vec3 spot(const End& e, float alpha = 1) const;
    struct Cable { End a, b; float length; float strain = 0; };
    struct Booster { End on; glm::vec3 dir; float left = -1; float strain = 0; };   // dir: the push, in the frame of the object. left: seconds of burn
    struct Rocket { glm::vec3 pos, vel; float age = 0, kg = 3; bool bomb = false; };
    struct Timer { ObjectId id; float left; float kg; bool touch = false; glm::vec3 vel{0}; };      // touch: it does not wait, but goes off on the first thing it hits. vel: how fast it was a step ago
    struct Trace { glm::vec3 a, b; float age = 0; bool heavy = false; };
    const std::vector<Cable>& cables() const { return cables_; }
    const std::optional<End>& first() const { return first_; }
    const std::vector<Booster>& boosters() const { return boosters_; }
    const std::vector<Rocket>& rockets() const { return rockets_; }
    const std::vector<Timer>& timers() const { return timers_; }
    const std::vector<Trace>& traces() const { return traces_; }
    std::optional<glm::vec3> beam() const { return beam_; }      // where the laser ends
    std::optional<glm::vec3> spray() const { return spray_; }    // the direction of the flames or the foam
    std::optional<glm::vec3> chip() const { return chip_; }      // where the jackhammer works
    std::optional<glm::vec3> mark() const { return strikes_.empty() ? std::nullopt : std::optional(mark_); }
    bool reeling() const { return reeling_; }
    float kick() const { return kick_; }                     // 1 just after a shot
    std::vector<Tool> takeShots() { return std::exchange(shots_, {}); }   // what was fired or put down, for the sounds
    int busy() const { return static_cast<int>(rockets_.size() + timers_.size() + strikes_.size()); }

private:
    void bullet(const Aim& aim, glm::vec3 dir, float energy, float reach, int through, bool heavy);
    std::optional<End> attach(const Aim& aim, float reach) const;
    void pullAt(const End& e, glm::vec3 force, float& strain);
    void burnBoosters();
    void pullCables();
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    glm::vec3 scatter(glm::vec3 dir, float wide);

    Physics& physics_;
    Destruction& destruction_;
    Fire& fire_;
    std::vector<Cable> cables_;
    std::optional<End> first_;
    std::vector<Booster> boosters_;
    std::vector<Rocket> rockets_;
    std::vector<Timer> timers_;
    std::vector<Trace> traces_;
    std::vector<Tool> shots_;
    std::vector<std::pair<float, glm::vec3>> strikes_;       // bombs still to come: when, and where they start
    std::optional<glm::vec3> beam_, spray_, chip_;
    glm::vec3 muzzle_{0}, mark_{0};
    float wait_ = 0, kick_ = 0;
    int beat_ = 0;
    bool reeling_ = false;
    std::mt19937 rng_{11};
};
} // namespace fr
