#pragma once
// The tools that break things: sledgehammer, explosive charges and a cutter.
#include "destruction/destruction.h"
#include "tools/grabber.h"

namespace fr {
enum class Tool : int { Hands, Gravity, Hammer, Charges, Cutter, Repair, Scanner, Build, Count };
constexpr const char* kToolNames[] = {"Hands", "Gravity gun", "Sledgehammer", "Charges", "Cutter", "Repair gun", "Scanner", "Builder"};

class Breaker {
public:
    static constexpr float kReach = 3.6f, kPlaceReach = 7.0f, kCutReach = 4.5f, kSwing = 0.42f, kCutTime = 0.7f;
    static constexpr int kMaxCharges = 12;
    Breaker(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}

    std::optional<RayHit> look(Tool t, const Aim& aim) const;    // what the tool would work on
    void press(Tool t, const Aim& aim);                          // the use key went down
    void step(Tool t, const Aim& aim, bool held);                // one fixed physics step
    int detonate();                                              // sets off every charge; returns how many
    void clear();

    struct Charge { ObjectId on; glm::vec3 at, normal; float kg; };   // relative to the object it sticks to
    const std::vector<Charge>& charges() const { return charges_; }
    float swing() const { return swing_ / kSwing; }              // 1 at the start of a blow, 0 at rest
    float cutting() const { return std::min(1.0f, cut_ * cutSpeed / kCutTime); }
    std::optional<glm::vec3> spark() const { return spark_; }

    int placed() const { return placed_; }                       // since the last clear()
    int waiting() const { return static_cast<int>(charges_.size() + fuse_.size()); }
    float hammerForce = 1, chargeSize = 2;                       // player settings
    float cutSpeed = 1, fuseGap = 0.09f;                         // better with research. fuseGap: seconds from one charge to the next
    int limit = kMaxCharges;                                     // charges that may be placed at once
    int budget = 1 << 30;                                        // and in all, on a job

private:
    Physics& physics_;
    Destruction& destruction_;
    std::vector<Charge> charges_;
    std::vector<std::pair<float, Charge>> fuse_;                 // charges that go off a moment apart
    float swing_ = 0, cut_ = 0;
    int placed_ = 0;
    bool struck_ = true;
    ObjectId cutOn_ = kNoObject;
    std::optional<glm::vec3> spark_;
};
} // namespace fr
