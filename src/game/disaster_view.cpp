// Disasters as the player meets them: starting them, and how they look and sound. What they do is in disasters.cpp.
#include "game/app.h"
#include <algorithm>
#include <cmath>

namespace fr {
void App::startDisaster(Disasters::Kind k) {
    if (work_.active()) { say("No disasters in a challenge"); return; }
    const Grabber::Aim now = aim(1);
    const glm::vec3 me = player_->feet(1);
    glm::vec3 to = me;
    if (k != Disasters::Kind::Quake) {                       // where the player looks, or else ahead on the ground
        if (const auto h = pick(*physics_, now, 320); h && glm::distance(h->point, me) > 6) to = h->point;
        else to = me + glm::normalize(glm::vec3(now.dir.x, 0, now.dir.z) + glm::vec3(0, 0, 1e-4f)) * 60.0f;
        to.y = std::max(to.y, 0.0f);
    }
    say(disasters_->start(k, to, me));
    recount_ = 0;
}

void App::showDisasters(float dt) {
    if (dt <= 0) return;
    static uint32_t seed = 77;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    auto times = [&](float rate) { const float n = rate * dt; return static_cast<int>(n) + (random(0, 1) < n - std::floor(n)); };
    const glm::vec3 me = player_->feet(1);
    gloom_ += ((disasters_->tornado() ? 1.0f : 0.0f) - gloom_) * (1 - std::exp(-0.5f * dt));
    if (gloom_ < 0.004f) gloom_ = 0;
    if (const float s = disasters_->shaking(me); s > 0) shake_ = std::max(shake_, s * 1.35f);
    if (disasters_->quake()) if (const float s = disasters_->shaking(me); s > 0.1f) for (int k = times(16 * s); k > 0; --k) {
        const float a = random(0, 6.283f), r = random(4, 45);
        effects_.smoke(me + glm::vec3(std::cos(a) * r, 0.3f, std::sin(a) * r), {random(-0.6f, 0.6f), 1.2f, random(-0.6f, 0.6f)}, random(1, 2.4f), {0.44f, 0.41f, 0.36f, 0.34f}, 2.2f);
    }
    for (const Disasters::Meteor& m : disasters_->meteors()) if (m.wait <= 0) for (int k = times(m.size > 3 ? 90.0f : 26.0f); k > 0; --k) {
        const glm::vec3 at = glm::mix(m.prev, m.pos, random(-1, 1)) + glm::vec3(random(-0.3f, 0.3f), random(-0.3f, 0.3f), random(-0.3f, 0.3f)) * m.size;
        if (k % 2) effects_.flame(at, m.vel * 0.15f, m.size * 0.9f);
        else effects_.smoke(at, m.vel * 0.05f, m.size * 0.8f, {0.16f, 0.14f, 0.13f, 0.55f}, 2.4f);
    }
}

void App::drawDisasters(std::vector<DrawItem>& out, std::vector<Dust>& dust, const std::optional<Disasters::Tornado>& t, const std::vector<Disasters::Meteor>& meteors, float time, glm::vec3 eye) const {
    for (const Disasters::Meteor& m : meteors) if (m.wait <= 0) {
        DrawItem d;
        d.mesh = MeshId::Rock;
        d.pos = glm::mix(m.prev, m.pos, alpha_);
        d.rot = glm::angleAxis(time * 5, glm::normalize(glm::vec3(0.4f, 1, 0.2f)));
        d.size = glm::vec3(m.size);
        d.surface = static_cast<int>(Surface::Stone);
        d.tint = {1.6f, 0.55f, 0.16f};
        d.glow = 45;
        out.push_back(d);
        // A bright halo, large enough to be seen from far away.
        const float far = glm::distance(d.pos, eye);
        dust.push_back({d.pos, m.size * 2.4f + far * 0.035f, {9, 3.4f, 0.8f, 0.85f}, time});
    }
    if (!t) return;
    const float grown = std::min({1.0f, t->age / 3, t->left / 2});
    constexpr float tall = Disasters::kFunnel;
    // The funnel: rings of dust, narrow at the ground and wide at the clouds, turning faster near the ground.
    constexpr int n = 210;
    for (int i = 0; i < n; ++i) {
        const float k = (static_cast<float>(i) + 0.5f) / n, rise = std::fmod(k + time * 0.035f, 1.0f), h = std::pow(rise, 1.25f) * tall;
        const float wide = 2.6f + 0.05f * h + 0.0019f * h * h, a = static_cast<float>(i) * 2.399f + time * (5.5f / (1 + 0.035f * h));
        const glm::vec3 lean(std::sin(time * 0.6f + h * 0.03f) * h * 0.09f, 0, std::cos(time * 0.45f + h * 0.025f) * h * 0.09f);
        const float edge = std::min({1.0f, rise * 12, (1 - rise) * 6});
        const glm::vec3 colour = glm::mix(glm::vec3(0.27f, 0.23f, 0.18f), glm::vec3(0.19f, 0.19f, 0.20f), rise);
        dust.push_back({t->at + lean + glm::vec3(std::cos(a) * wide, h + 0.6f, std::sin(a) * wide), (3.6f + 0.13f * h) * 1.5f, {colour, 0.72f * grown * edge}, a + static_cast<float>(i)});
    }
    for (int i = 0; i < 46; ++i) {                           // the skirt of dirt on the ground
        const float a = static_cast<float>(i) * 2.399f + time * 2.6f, r = 5 + 11 * std::fmod(static_cast<float>(i) * 0.618f, 1.0f);
        dust.push_back({t->at + glm::vec3(std::cos(a) * r, 1.2f + std::fmod(static_cast<float>(i) * 0.37f, 1.0f) * 3, std::sin(a) * r), 6.5f, {0.36f, 0.31f, 0.25f, 0.50f * grown}, a});
    }
    for (int i = 0; i < 90; ++i) {                           // splinters and leaves in the air, only for show
        const float k = std::fmod(static_cast<float>(i) * 0.618f + time * 0.05f, 1.0f), h = 1 + k * 60, r = 6 + 0.13f * h + 9 * std::fmod(static_cast<float>(i) * 0.37f, 1.0f);
        const float a = static_cast<float>(i) * 2.399f + time * 4.2f / (1 + 0.03f * h);
        DrawItem d;
        d.pos = t->at + glm::vec3(std::cos(a) * r, h, std::sin(a) * r);
        d.rot = glm::normalize(glm::quat(std::cos(time * 3 + a), std::sin(time * 2.1f + a), std::sin(time * 1.7f), 0.3f));
        d.size = glm::vec3(0.75f, 0.06f, 0.30f) * (0.7f + 0.9f * std::fmod(static_cast<float>(i) * 0.71f, 1.0f)) * grown;
        d.surface = static_cast<int>(i % 3 ? Surface::Wood : Surface::PaintedSmooth);
        d.tint = i % 3 ? glm::vec3(0.6f, 0.45f, 0.32f) : glm::vec3(0.35f, 0.38f, 0.40f);
        out.push_back(d);
    }
}

void App::hearDisasters() {
    const glm::vec3 me = player_->eye(1);
    if (const float s = disasters_->shaking(me); s > 0) sound_.hum(Loop::Rumble, std::min(1.0f, s * 0.95f), 0.62f + 0.2f * s);
    if (const auto& t = disasters_->tornado()) {
        const float grown = std::min({1.0f, t->age / 3, t->left / 2});
        const glm::vec3 near(t->at.x, std::min(me.y, Disasters::kFunnel), t->at.z);
        sound_.hum(Loop::Wind, near, 1.0f * grown, 0.55f, 45);
        sound_.hum(Loop::Booster, near, 0.55f * grown, 0.32f, 38);
    }
    for (const Disasters::Meteor& m : disasters_->meteors()) if (m.wait <= 0) sound_.hum(Loop::Booster, m.pos, m.size > 3 ? 1.0f : 0.6f, m.size > 3 ? 0.55f : 0.9f, m.size > 3 ? 110.0f : 50.0f);
    if (const size_t n = disasters_->meteors().size(); n != meteors_) {
        if (n < meteors_) sound_.play(Snd::Thunder, me, 0.7f, 0.7f, 100);         // one has landed: the echo of it
        meteors_ = n;
    }
}
} // namespace fr
