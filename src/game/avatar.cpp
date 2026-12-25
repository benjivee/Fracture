// The player as others would see them: someone in a hoodie, jeans and white shoes, moved joint by joint.
#include "destruction/patterns.h"
#include "game/app.h"
#include "render/body.h"
#include <algorithm>
#include <cmath>

namespace fr {
void App::drawAvatar(std::vector<DrawItem>& out, const Walker& w, const glm::vec3* grip) const {
    const glm::vec3 up(0, 1, 0), X(1, 0, 0), Z(0, 0, 1);
    const float speed = glm::length(glm::vec2(w.velocity.x, w.velocity.z)), go = std::clamp(speed / 3.8f, 0.0f, 1.0f), run = std::clamp((speed - 3.8f) / 3.0f, 0.0f, 1.0f);
    const float s = w.stride, crouch = w.crouch, still = 1 - go, breath = std::sin(clock_ * 1.7f) * still;
    const bool air = !w.ground, carry = w.carry;
    const glm::quat face = glm::angleAxis(w.bodyYaw, up);

    const glm::vec3 hoodie(0.33f, 0.075f, 0.055f), denim(0.055f, 0.085f, 0.150f), skin(0.62f, 0.395f, 0.285f), hair(0.050f, 0.030f, 0.020f), shoe(0.72f, 0.72f, 0.70f), sole(0.86f, 0.85f, 0.81f), dark(0.020f, 0.016f, 0.014f);
    auto put = [&](BodyPart part, glm::vec3 pos, glm::quat rot, glm::vec3 tint, Surface surf, float rough = 1.0f, glm::vec3 scale = glm::vec3(1)) {
        DrawItem d;
        d.cell = cellMeshCount() + static_cast<int>(part);
        d.pos = pos;
        d.rot = rot;
        d.size = scale;
        d.surface = static_cast<int>(surf);
        d.tint = tint;
        d.roughness = rough;
        out.push_back(d);
    };
    auto detail = [&](MeshId mesh, glm::vec3 pos, glm::quat rot, glm::vec3 size, glm::vec3 tint, float rough) {
        DrawItem d;
        d.mesh = mesh;
        d.pos = pos;
        d.rot = rot;
        d.size = size;
        if (mesh == MeshId::SoftBox) d.bevel = std::min({size.x, size.y, size.z}) * 0.45f;
        d.surface = static_cast<int>(Surface::Plastic);
        d.tint = tint;
        d.roughness = rough;
        out.push_back(d);
    };

    constexpr float thigh = 0.43f, shin = 0.43f, ankleHigh = 0.072f;
    const float bend = crouch * 1.05f;                       // half the knee angle when crouched
    const float bob = std::abs(std::cos(s)) * 0.035f * go;
    const glm::quat pelvis = face * glm::angleAxis(std::sin(s) * 0.10f * go, up) * glm::angleAxis(std::cos(s) * 0.035f * go, Z);
    const glm::vec3 hip = w.feet + up * (ankleHigh + (thigh + shin) * std::cos(bend) + bob - 0.02f * go - 0.006f * still * (1 - crouch));

    for (float side : {-1.0f, 1.0f}) {
        const float ph = s + (side > 0 ? 3.14159265f : 0.0f);
        float swing = std::sin(ph) * (0.52f + 0.28f * run) * go, knee = std::max(0.0f, std::cos(ph)) * (0.75f + 0.65f * run) * go + 0.08f * still * (1 - crouch);
        if (air) { swing = side > 0 ? 0.55f : -0.15f; knee = side > 0 ? 0.95f : 0.45f; }
        else swing += 0.04f * still * (1 - crouch);
        const glm::quat out1 = face * glm::angleAxis(side * (0.05f + 0.10f * crouch) * (1 - run), Z);        // the feet stand a little apart
        const glm::quat a = out1 * glm::angleAxis(swing + bend, X), b = a * glm::angleAxis(-(knee + 2 * bend), X);
        const glm::vec3 joint = hip + pelvis * glm::vec3(side * 0.085f, -0.015f, 0), k = joint + a * glm::vec3(0, -thigh, 0), ankle = k + b * glm::vec3(0, -shin, 0);
        put(BodyPart::Thigh, joint, a, denim, Surface::Fabric);
        put(BodyPart::Shin, k, b, denim, Surface::Fabric);
        const float roll = air ? -0.45f : go * (std::sin(ph) * 0.25f - knee * 0.45f);
        const glm::quat foot = face * glm::angleAxis(-side * 0.14f * (1 - run), up) * glm::angleAxis(roll, X);
        put(BodyPart::Shoe, ankle, foot, shoe, Surface::Fabric, 0.8f);
        put(BodyPart::Sole, ankle + foot * glm::vec3(0, -0.055f, 0), foot, sole, Surface::Plastic, 1.3f);
        for (int i = 0; i < 4; ++i) detail(MeshId::SoftBox, ankle + foot * glm::vec3(0, 0.044f - 0.0085f * static_cast<float>(i) - 0.0015f * static_cast<float>(i * i), -0.060f - 0.021f * static_cast<float>(i)), foot * glm::angleAxis(0.42f, X), {0.044f, 0.007f, 0.009f}, {0.80f, 0.80f, 0.78f}, 1.5f);    // laces
    }
    put(BodyPart::Hips, hip, pelvis, denim, Surface::Fabric);

    // The trunk leans into the walk and turns against the hips.
    const glm::quat lean = face * glm::angleAxis(-(0.04f * go + 0.15f * run + 0.42f * crouch), X) * glm::angleAxis(-std::sin(s) * (0.10f + 0.08f * run) * go, up);
    auto on = [&](glm::vec3 p) { return hip + lean * p; };
    put(BodyPart::Chest, on({0, 0, 0}), lean, hoodie, Surface::Fabric, 1.0f, {1 + 0.006f * breath, 1, 1 + 0.014f * breath});
    detail(MeshId::SoftBox, on({0, 0.105f, -0.108f}), lean, {0.215f, 0.135f, 0.030f}, hoodie * 0.90f, 1.6f);       // the pocket
    for (float side : {-1.0f, 1.0f}) {                       // the strings of the hood
        detail(MeshId::SoftBox, on({side * 0.036f, 0.440f, -0.117f}), lean * glm::angleAxis(-0.13f, X), {0.007f, 0.135f, 0.007f}, sole, 1.4f);
        detail(MeshId::SoftBox, on({side * 0.036f, 0.366f, -0.127f}), lean, {0.009f, 0.018f, 0.009f}, dark, 0.8f);
    }

    const glm::vec3 nape = on({0, 0.555f, 0.004f});
    put(BodyPart::Neck, nape, lean, skin, Surface::Plastic, 1.5f);
    const glm::quat headRot = glm::angleAxis(w.bodyYaw + std::clamp(std::remainder(w.yaw - w.bodyYaw, 6.2831853f), -1.0f, 1.0f), up) * glm::angleAxis(std::clamp(w.pitch, -0.7f, 0.6f) * 0.7f, X);
    const glm::vec3 head = nape + lean * glm::vec3(0, 0.070f, -0.006f) + headRot * glm::vec3(0, 0.090f, -0.010f);
    auto of = [&](glm::vec3 p) { return head + headRot * p; };
    put(BodyPart::Head, head, headRot, skin, Surface::Plastic, 1.5f);
    put(BodyPart::Hair, head, headRot, hair, Surface::Fabric, 0.75f);
    const bool blink = std::fmod(clock_, 3.7f) < 0.13f;
    for (float side : {-1.0f, 1.0f}) {
        if (!blink) {
            detail(MeshId::Sphere, of({side * 0.031f, 0.018f, -0.0745f}), headRot, {0.026f, 0.015f, 0.018f}, {0.80f, 0.79f, 0.76f}, 0.5f);
            detail(MeshId::Sphere, of({side * 0.031f, 0.018f, -0.0808f}), headRot, {0.0125f, 0.0128f, 0.0070f}, {0.055f, 0.032f, 0.018f}, 0.3f);
        }
        detail(MeshId::SoftBox, of({side * 0.032f, 0.0395f, -0.0815f}), headRot * glm::angleAxis(side * -0.10f, Z) * glm::angleAxis(side * -0.30f, up), {0.034f, 0.0065f, 0.007f}, hair, 1.6f);
    }
    detail(MeshId::SoftBox, of({0, -0.060f, -0.0885f}), headRot, {0.040f, 0.0075f, 0.007f}, skin * glm::vec3(0.72f, 0.50f, 0.48f), 1.2f);

    for (float side : {-1.0f, 1.0f}) {
        const float ph = s + (side > 0 ? 0.0f : 3.14159265f);
        float swing = std::sin(ph) * (0.42f + 0.38f * run) * go + 0.04f, elbow = 0.18f + 0.30f * go + 0.85f * run, apart = 0.10f;
        if (air) { swing = 0.35f; elbow = 0.7f; apart = 0.35f; }
        glm::quat base = lean;
        if (carry) { swing = 1.0f + w.pitch * 0.8f; elbow = 0.55f; base = glm::angleAxis(w.yaw, up); apart = -0.10f; }
        glm::quat a = base * glm::angleAxis(side * apart, Z) * glm::angleAxis(swing, X), b = a * glm::angleAxis(elbow, X) * glm::angleAxis(side * 0.25f * run, up);
        const glm::vec3 shoulder = on({side * 0.180f, 0.440f + 0.003f * breath, 0.004f});
        constexpr float upper = 0.275f, fore = 0.245f, palm = 0.075f;
        if (grip && side > 0) {                              // the hand holds the tool: the elbow follows from where both ends are
            const glm::vec3 way = *grip - shoulder;
            const float lower = fore + palm, far = std::clamp(glm::length(way), 0.12f, upper + lower - 0.004f), open = std::acos(std::clamp((upper * upper + far * far - lower * lower) / (2 * upper * far), -1.0f, 1.0f));
            const glm::vec3 dir = glm::normalize(way), out2 = glm::normalize(lean * glm::vec3(0.35f, -1, 0.45f)), bent = glm::normalize(out2 - dir * glm::dot(out2, dir));
            const glm::vec3 down = dir * std::cos(open) + bent * std::sin(open), e2 = shoulder + down * upper, on2 = glm::normalize(shoulder + dir * far - e2);
            const glm::vec3 ahead = glm::angleAxis(w.yaw, up) * glm::vec3(0, 0, -1);
            auto hang = [&](glm::vec3 d) {                   // -y along the bone, the front as far forward as that allows
                const glm::vec3 y = -d, z = -glm::normalize(ahead - y * glm::dot(ahead, y) + y * 1e-4f), x = glm::normalize(glm::cross(y, z));
                return glm::quat_cast(glm::mat3(x, y, glm::cross(x, y)));
            };
            a = hang(down);
            b = hang(on2);
        }
        const glm::vec3 e = shoulder + a * glm::vec3(0, -upper, 0), wrist = e + b * glm::vec3(0, -fore, 0);
        put(BodyPart::Sleeve, shoulder, a, hoodie, Surface::Fabric);
        put(BodyPart::Arm, e, b, hoodie, Surface::Fabric);
        put(BodyPart::Hand, wrist, b * glm::angleAxis(-side * 0.25f, up), skin, Surface::Plastic, 1.5f);
    }
}
} // namespace fr
