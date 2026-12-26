#include "player/player.h"
#include "physics/land.h"
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/RotatedTranslatedShape.h>
#include <algorithm>
#include <cmath>

namespace fr {
using namespace JPH;

static RefConst<Shape> capsule(float height, float radius) {
    const float half = height * 0.5f - radius;
    return new RotatedTranslatedShape(Vec3(0, half + radius, 0), Quat::sIdentity(), new CapsuleShape(half, radius));
}

Player::Player(Physics& physics) : physics_(physics) {
    stand_ = capsule(kStandHeight, kRadius);
    crouch_ = capsule(kCrouchHeight, kRadius);
    CharacterVirtualSettings s;
    s.mShape = stand_;
    s.mMass = 80.0f;
    s.mMaxStrength = 450.0f;                         // newtons, about a strong push
    s.mMaxSlopeAngle = DegreesToRadians(50.0f);
    s.mSupportingVolume = Plane(Vec3::sAxisY(), -kRadius);
    s.mInnerBodyShape = stand_;                      // lets moving objects hit the player
    s.mInnerBodyLayer = layer::Player;
    body_ = new CharacterVirtual(&s, RVec3::sZero(), Quat::sIdentity(), 0, &physics.system());
}

void Player::teleport(glm::vec3 feet, float yaw, float pitch) {
    body_->SetPosition(toJolt(feet));
    body_->SetLinearVelocity(Vec3::sZero());
    prev_ = curr_ = feet;
    yaw_ = bodyYaw_ = yaw;
    pitch_ = pitch;
}

void Player::mount(const Ride& r) {
    if (!ride_) { body_->SetPosition(RVec3(0, -200, 0)); body_->SetLinearVelocity(Vec3::sZero()); }
    ride_ = r;
    prev_ = r.prev.pos;
    curr_ = r.curr.pos;
}

void Player::look(float dy, float dp) {
    yaw_ = std::remainder(yaw_ + dy, 6.2831853f);
    pitch_ = std::clamp(pitch_ + dp, -1.53f, 1.53f);
}

void Player::step(const MoveInput& in) {
    constexpr float dt = Physics::kStep;
    PhysicsSystem& sys = physics_.system();
    const DefaultBroadPhaseLayerFilter bp = sys.GetDefaultBroadPhaseLayerFilter(layer::Player);
    const DefaultObjectLayerFilter ol = sys.GetDefaultLayerFilter(layer::Player);

    if (in.crouch != crouched_) {
        const RefConst<Shape>& target = in.crouch ? crouch_ : stand_;
        // Standing up fails, and the player stays crouched, when something is overhead.
        if (body_->SetShape(target, in.crouch ? FLT_MAX : 0.03f, bp, ol, {}, {}, physics_.temp())) {
            body_->SetInnerBodyShape(target);
            crouched_ = in.crouch;
        }
    }

    const glm::vec3 fwd(-std::sin(yaw_), 0, -std::cos(yaw_)), right(std::cos(yaw_), 0, -std::sin(yaw_));
    glm::vec3 wish = right * in.move.x + fwd * in.move.y;
    if (glm::length(wish) > 1.0f) wish = glm::normalize(wish);
    wish *= crouched_ ? 1.9f : in.sprint ? 6.8f : 3.8f;

    body_->UpdateGroundVelocity();
    const glm::vec3 vel = velocity(), ground = toGlm(body_->GetGroundVelocity());
    const bool grounded = onGround() && vel.y - ground.y < 0.1f;
    glm::vec3 flat(vel.x, 0, vel.z);
    const glm::vec3 base = grounded ? glm::vec3(ground.x, 0, ground.z) : glm::vec3(0);
    const float rate = grounded ? (glm::length(wish) > 0.01f ? 11.0f : 14.0f) : 1.6f;
    if (grounded || glm::length(wish) > 0.01f) flat = glm::mix(flat, wish + base, 1.0f - std::exp(-rate * dt));

    const float g = physics_.settings().gravity;
    float up = grounded ? ground.y : vel.y;
    if (grounded && in.jump && !jumpHeld_ && !crouched_) up += std::sqrt(2.0f * 9.81f * 1.05f); // 1.05 m on Earth
    jumpHeld_ = in.jump;
    up -= g * dt;
    // Swimming: the head stays above the surface. Space goes up, V goes down.
    const float deep = water ? *water - toGlm(body_->GetPosition()).y : 0;
    swim_ = deep > 1.15f;
    climb_ = std::max(0, climb_ - 1);
    if (climb_ > 0) { up = vel.y - g * dt; flat = wish; }
    else if (deep > 0.4f) {
        const float slow = swim_ ? 0.55f : 1 - 0.3f * deep;
        const glm::vec3 push = wish * slow + stream * std::min(1.0f, deep);
        flat = glm::mix(glm::vec3(vel.x, 0, vel.z), push, 1.0f - std::exp(-6.0f * dt));
        if (swim_) {
            const float to = in.crouch ? -2.2f : in.jump ? 2.4f : std::clamp((deep - 1.38f) * 2.5f, -1.0f, 1.6f);
            up = glm::mix(vel.y, to, 1.0f - std::exp(-5.0f * dt));
            bool wall = false;                                 // at the edge, Space climbs out
            for (const auto& c : body_->GetActiveContacts()) wall |= c.mHadCollision && std::abs(c.mSurfaceNormal.GetY()) < 0.5f;
            if (in.jump && wall && deep < 1.75f) { up = std::sqrt(2 * g * (deep + 1.85f)); climb_ = 60; }   // high enough for the quay
        }
    }
    // Only a wind far stronger than any weather gets hold of a person.
    if (const float w = glm::length(wind); w > 18 && !swim_) {
        const float hold = std::min(1.0f, (w - 18) / 30) * (1.0f - std::exp(-1.6f * dt));
        flat += (glm::vec3(wind.x, 0, wind.z) - flat) * hold;
        if (wind.y > 14) up += (wind.y * 0.6f - up) * hold + g * dt;
    }
    // Far outside the map the steps get shorter, and in the end they lead back.
    if (const glm::vec2 back = land::homeward({curr_.x, curr_.z}); back != glm::vec2(0)) {
        const float much = glm::length(back), out = -(flat.x * back.x + flat.z * back.y) / much;
        if (out > 0) flat += glm::vec3(back.x, 0, back.y) * out;
        flat += glm::vec3(back.x, 0, back.y) * much * much * 0.8f;
    }
    if (toss.y > 0) { flat = {toss.x, 0, toss.z}; up = std::max(up, toss.y); }
    body_->SetLinearVelocity(Vec3(flat.x, up, flat.z));

    CharacterVirtual::ExtendedUpdateSettings ext;
    ext.mWalkStairsStepUp = Vec3(0, 0.35f, 0);
    ext.mStickToFloorStepDown = Vec3(0, -0.35f, 0);
    body_->ExtendedUpdate(dt, Vec3(0, -g, 0), ext, bp, ol, {}, {}, physics_.temp());

    prev_ = curr_;
    curr_ = toGlm(body_->GetPosition());
    if (curr_.y < -20.0f) teleport({0, 1, 8}, 0);

    const float speed = glm::length(glm::vec2(velocity().x - base.x, velocity().z - base.z));
    if (onGround()) stride_ = std::fmod(stride_ + speed * dt * 2.4f, 6.2831853f);
    if (speed > 0.4f) {
        const float heading = std::atan2(-velocity().x, -velocity().z);
        // Face the walking direction, but never turn the back to where the player aims.
        const float aimed = yaw_ + std::clamp(std::remainder(heading - yaw_, 6.2831853f), -0.9f, 0.9f);
        bodyYaw_ += std::remainder(aimed - bodyYaw_, 6.2831853f) * (1.0f - std::exp(-10.0f * dt));
    } else {
        const float off = std::remainder(yaw_ - bodyYaw_, 6.2831853f);
        if (std::abs(off) > 0.8f) bodyYaw_ += (off - std::copysign(0.8f, off)) * 0.2f;
    }
}

void Player::update(float dt) {
    view_ += ((mode_ == View::First ? 0.0f : 1.0f) - view_) * (1.0f - std::exp(-14.0f * dt));
    crouchBlend_ += ((crouched_ ? 1.0f : 0.0f) - crouchBlend_) * (1.0f - std::exp(-12.0f * dt));
}

glm::vec3 Player::eye(float alpha) const {
    if (ride_) return glm::mix(ride_->prev.pos, ride_->curr.pos, alpha) + glm::slerp(ride_->prev.rot, ride_->curr.rot, alpha) * ride_->eye;
    return feet(alpha) + glm::vec3(0, glm::mix(1.66f, 1.08f, crouchBlend_), 0);
}

void Player::nextView() {
    mode_ = static_cast<View>((static_cast<int>(mode_) + 1) % 3);
    if (mode_ != View::Behind) view_ = mode_ == View::Front ? 1.0f : 0.0f;   // to and from the front the picture jumps: there is no way round in between
}

Camera Player::gaze(float alpha) const {
    if (mode_ != View::Front) return camera(alpha, 1.2f);
    Camera c;
    c.rot = glm::angleAxis(yaw_, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch_, glm::vec3(1, 0, 0));
    c.forward = c.rot * glm::vec3(0, 0, -1);
    c.pos = eye(alpha);
    return c;
}

Camera Player::camera(float alpha, float fovY) const {
    Camera c;
    c.fovY = fovY;
    c.rot = glm::angleAxis(yaw_, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch_, glm::vec3(1, 0, 0));
    c.forward = c.rot * glm::vec3(0, 0, -1);
    c.pos = eye(alpha);
    if (mode_ == View::Front) {                             // ahead of the player, looking back
        c.rot = glm::angleAxis(yaw_ + 3.1415927f, glm::vec3(0, 1, 0)) * glm::angleAxis(-pitch_, glm::vec3(1, 0, 0));
        c.forward = c.rot * glm::vec3(0, 0, -1);
        if (ride_) c.pos = feet(alpha) + glm::vec3(0, ride_->up, 0);
        c.pos -= c.forward * physics_.cameraClearance(c.pos, -c.forward, ride_ ? ride_->back : 3.1f, 0.18f);
        return c;
    }
    if (ride_ && view_ > 0.01f) {
        const glm::vec3 above = feet(alpha) + glm::vec3(0, ride_->up, 0), from = glm::mix(c.pos, above, view_);
        c.pos = from - c.forward * physics_.cameraClearance(from, -c.forward, ride_->back, 0.18f) * view_;
        return c;
    }
    if (view_ > 0.01f) {
        // Two sweeps, first to the shoulder and then backwards, keep the camera out of walls.
        constexpr float r = 0.18f;
        const glm::vec3 side = c.rot * glm::normalize(glm::vec3(0.55f, 0.12f, 0));
        const float s = physics_.cameraClearance(c.pos, side, 0.56f, r) * view_;
        const glm::vec3 shoulder = c.pos + side * s;
        const float back = physics_.cameraClearance(shoulder, -c.forward, 3.1f, r) * view_;
        c.pos = shoulder - c.forward * back;
    }
    return c;
}
} // namespace fr
