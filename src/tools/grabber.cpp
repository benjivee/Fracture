#include "tools/grabber.h"
#include <algorithm>

namespace fr {

std::optional<RayHit> pick(const Physics& physics, const Aim& aim, float reach) {
    // In third person the ray starts behind the player, so reach is measured from the eyes.
    const float extra = glm::length(aim.origin - aim.eye);
    glm::vec3 from = aim.origin;
    float skip = 0;
    if (extra > 0.1f) { skip = std::max(0.0f, glm::dot(aim.eye - aim.origin, aim.dir)); from += aim.dir * skip; }
    auto hit = physics.raycast(from, aim.dir, reach + 0.6f);
    if (!hit || hit->object == kNoObject || glm::distance(hit->point, aim.eye) > reach) return std::nullopt;
    return hit;
}

std::optional<RayHit> Grabber::look(const Aim& aim) const {
    auto hit = pick(physics_, aim, kReach);
    return hit && physics_.objects()[hit->object].desc.dynamic ? hit : std::nullopt;
}

bool Grabber::grab(const Aim& aim, float yaw) {
    if (held_ != kNoObject) return false;
    auto hit = look(aim);
    if (!hit) return false;
    if (leaving_ != kNoObject) letGo();
    held_ = hit->object;
    const Object& o = *physics_.get(held_);
    distance_ = std::clamp(glm::distance(o.curr.pos, aim.eye), 1.6f, kReach);
    offset_ = glm::inverse(glm::angleAxis(yaw, glm::vec3(0, 1, 0))) * o.curr.rot;
    stuckSteps_ = 0;
    physics_.bodies().SetObjectLayer(o.body, layer::Held);
    physics_.bodies().ActivateBody(o.body);
    return true;
}

void Grabber::release() {
    if (held_ == kNoObject) return;
    // It stays unable to bump the player until it has moved clear.
    leaving_ = held_;
    leavingSteps_ = 0;
    held_ = kNoObject;
    straining_ = false;
}

void Grabber::letGo() {
    if (Object* o = physics_.get(leaving_)) physics_.bodies().SetObjectLayer(o->body, layer::Moving);
    leaving_ = kNoObject;
}

void Grabber::throwObject(const glm::vec3& dir) {
    Object* o = physics_.get(held_);
    if (!o) { forget(); return; }
    const float speed = std::min(kMaxThrowSpeed, kThrowImpulse * strength / o->mass);
    physics_.bodies().AddLinearVelocity(o->body, toJolt(dir * speed));
    release();
}

void Grabber::rotate(float yaw, float pitch, const glm::quat& camera) {
    const glm::vec3 right = camera * glm::vec3(1, 0, 0);
    const glm::quat head = glm::angleAxis(0.0f, glm::vec3(0, 1, 0));
    offset_ = glm::normalize(head * glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch, right) * offset_);
}

void Grabber::scroll(float amount) { distance_ = std::clamp(distance_ + amount * 0.25f, 1.4f, kReach + 1.0f); }

void Grabber::step(const Aim& aim, float yaw) {
    if (leaving_ != kNoObject) {
        const Object* o = physics_.get(leaving_);
        const float clear = o ? glm::length(o->desc.size) * 0.5f + 0.9f : 0;
        if (!o || ++leavingSteps_ > 90 || glm::distance(o->curr.pos, aim.eye - glm::vec3(0, 0.8f, 0)) > clear) letGo();
    }
    if (held_ == kNoObject) return;
    Object* o = physics_.get(held_);
    if (!o) { forget(); return; }

    JPH::BodyInterface& bi = physics_.bodies();
    const float dt = Physics::kStep, g = physics_.settings().gravity, limit = kBaseForce * strength;
    const float hold = std::max(distance_, glm::length(o->desc.size) * 0.5f + 0.5f);
    const glm::vec3 target = aim.eye + aim.dir * hold;
    const glm::vec3 pos = toGlm(bi.GetPosition(o->body)), vel = toGlm(bi.GetLinearVelocity(o->body));

    glm::vec3 want = (target - pos) * 13.0f;
    if (glm::length(want) > 14.0f) want = glm::normalize(want) * 14.0f;
    glm::vec3 force = (want - vel) * (o->mass / dt) * 0.6f + glm::vec3(0, o->mass * g, 0);
    straining_ = glm::length(force) > limit;
    if (straining_) force *= limit / glm::length(force);
    bi.AddForce(o->body, toJolt(force));

    const glm::quat wantRot = glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * offset_;
    glm::quat diff = glm::normalize(wantRot * glm::inverse(toGlm(bi.GetRotation(o->body))));
    if (diff.w < 0) diff = -diff;
    const float angle = 2.0f * std::acos(std::clamp(diff.w, -1.0f, 1.0f));
    const glm::vec3 axis = angle > 1e-3f ? glm::normalize(glm::vec3(diff.x, diff.y, diff.z)) : glm::vec3(0);
    const float control = std::clamp(limit / (o->mass * 9.81f * 1.5f), 0.0f, 1.0f);
    const glm::vec3 spin = toGlm(bi.GetAngularVelocity(o->body));
    bi.SetAngularVelocity(o->body, toJolt(glm::mix(spin, axis * std::min(angle * 12.0f, 9.0f), 0.35f * control)));

    // Give up when it is wedged, or far too heavy to follow.
    stuckSteps_ = glm::distance(pos, target) > 1.8f ? stuckSteps_ + 1 : 0;
    if (stuckSteps_ > 60) release();
}
} // namespace fr
