#pragma once
// Player movement and the three cameras: through the eyes, from behind, and from the front.
#include "physics/physics.h"
#include <Jolt/Physics/Character/CharacterVirtual.h>

namespace fr {

struct MoveInput {
    glm::vec2 move{0};      // x = right, y = forward
    bool sprint = false, crouch = false, jump = false;
};

struct Camera {
    glm::vec3 pos{0};
    glm::vec3 forward{0, 0, -1};
    glm::quat rot{1, 0, 0, 0};
    float fovY = 1.2f;
};

class Player {
public:
    static constexpr float kStandHeight = 1.80f, kCrouchHeight = 1.20f, kRadius = 0.32f;

    explicit Player(Physics& physics);
    void teleport(glm::vec3 feet, float yaw, float pitch = 0);
    void look(float yawDelta, float pitchDelta);
    void step(const MoveInput& in);                    // one fixed physics step
    void update(float dt);                             // smooth camera values, every frame
    // In a vehicle: the camera hangs behind it or looks out of its cab, and the body on foot is put away.
    struct Ride { Transform prev, curr; glm::vec3 eye; float back, up; };
    std::optional<float> water;                        // the height of the water here, set before every step
    glm::vec3 stream{0};                               // running water or snow that carries the player, set before every step
    glm::vec3 toss{0};                                 // when not 0, the speed that something hot underfoot gives the player
    glm::vec3 wind{0};                                 // a storm that can carry the player, set before every step
    bool swimming() const { return swim_; }
    void mount(const Ride& r);
    void dismount() { ride_.reset(); }
    bool riding() const { return ride_.has_value(); }
    enum class View { First, Behind, Front };
    void nextView();                                   // first person, from behind, from the front, and round again
    void setView(View v) { mode_ = v; view_ = v == View::First ? 0.0f : 1.0f; }
    View view() const { return mode_; }

    Camera camera(float alpha, float fovY) const;      // what is on the screen
    Camera gaze(float alpha) const;                    // where the player looks and aims: the same, except seen from the front
    glm::vec3 feet(float alpha) const { return glm::mix(prev_, curr_, alpha); }
    glm::vec3 eye(float alpha) const;
    glm::vec3 velocity() const { return toGlm(body_->GetLinearVelocity()); }
    bool onGround() const { return body_->GetGroundState() == JPH::CharacterVirtual::EGroundState::OnGround; }
    bool bodyVisible() const { return view_ > 0.35f; }
    bool crouching() const { return crouched_; }
    float yaw() const { return yaw_; }
    float pitch() const { return pitch_; }
    float bodyYaw() const { return bodyYaw_; }
    float stride() const { return stride_; }           // walk cycle position, radians
    float crouchAmount() const { return crouchBlend_; }

private:
    Physics& physics_;
    JPH::Ref<JPH::CharacterVirtual> body_;
    JPH::RefConst<JPH::Shape> stand_, crouch_;
    std::optional<Ride> ride_;
    glm::vec3 prev_{0}, curr_{0};
    float yaw_ = 0, pitch_ = 0, bodyYaw_ = 0, stride_ = 0;
    float view_ = 0, crouchBlend_ = 0;
    View mode_ = View::First;
    bool crouched_ = false, jumpHeld_ = false, swim_ = false;
    int climb_ = 0;                                    // steps left of pulling oneself out of the water
};
} // namespace fr
