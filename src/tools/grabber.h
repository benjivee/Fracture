#pragma once
// The object grabber: picks up, holds, rotates and throws real physics objects.
// It pulls with a limited force, so heavy things lag behind and very heavy ones will not lift.
#include "player/player.h"

namespace fr {
struct Aim { glm::vec3 origin, dir, eye; };            // the camera, where it points, and the player's eyes
std::optional<RayHit> pick(const Physics& p, const Aim& aim, float reach);   // what is under the crosshair within reach

class Grabber {
public:
    using Aim = fr::Aim;
    static constexpr float kReach = 5.5f;
    static constexpr float kBaseForce = 1600.0f;      // newtons at strength 1, lifts about 160 kg
    static constexpr float kThrowImpulse = 420.0f;    // newton seconds at strength 1
    static constexpr float kMaxThrowSpeed = 16.0f;

    explicit Grabber(Physics& p) : physics_(p) {}

    // The gravity gun is the same grabber with a long reach and far more force.
    static constexpr float kGunReach = 26, kGunForce = 60000, kGunImpulse = 16000, kGunSpeed = 30;

    std::optional<RayHit> look(const Aim& aim, float reach = kReach) const;  // what the player could pick up
    bool grab(const Aim& aim, float yaw, bool gun = false);
    int pulse(const Aim& aim);                         // pushes away everything loose in front; returns how many
    void release();
    void throwObject(const glm::vec3& dir);
    void rotate(float yaw, float pitch, const glm::quat& camera);
    void scroll(float amount);
    void step(const Aim& aim, float yaw);              // one fixed physics step
    void forget() { held_ = kNoObject; leaving_ = kNoObject; }

    ObjectId held() const { return held_; }
    bool straining() const { return straining_; }
    bool byGun() const { return gun_; }
    float strength = 1.0f;
    float gunPower = 1.0f;                             // better with research

private:
    void letGo();
    Physics& physics_;
    ObjectId held_ = kNoObject, leaving_ = kNoObject;
    glm::quat offset_{1, 0, 0, 0};                     // orientation relative to the player's heading
    float distance_ = 2.5f;
    int leavingSteps_ = 0, stuckSteps_ = 0;
    bool straining_ = false, gun_ = false;
};
} // namespace fr
