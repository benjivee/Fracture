// Disasters as the player meets them: starting them, and how they look and sound. What they do is in disasters.cpp.
#include "game/app.h"
#include <algorithm>
#include <imgui.h>
#include <cmath>
#include <glm/gtx/quaternion.hpp>

namespace fr {
void App::startDisaster(Disasters::Kind k) {
    if (work_.active()) { say("No disasters in a challenge"); return; }
    if (k == Disasters::Kind::Flood) { say(slides_->flood()); return; }
    if (k == Disasters::Kind::Tsunami) { say(slides_->surge()); return; }
    if (k == Disasters::Kind::Volcano) { say(slides_->erupt()); return; }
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

void App::drawDisasters(std::vector<DrawItem>& out, std::vector<Dust>& dust, const Doom& x, float time, glm::vec3 eye) const {
    drawNuclear(out, dust, x, eye);
    const auto& t = x.tornado;
    const auto& meteors = x.meteors;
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

// The bombs on their way down, and what stands over the place afterwards. All of the cloud follows from its age, so a replay can run it backwards.
void App::drawNuclear(std::vector<DrawItem>& out, std::vector<Dust>& dust, const Doom& x, glm::vec3 eye) const {
    auto item = [&](MeshId mesh, glm::vec3 pos, glm::quat rot, glm::vec3 size, glm::vec3 tint, float glow = 0) {
        DrawItem d;
        d.mesh = mesh;
        d.pos = pos;
        d.rot = rot;
        d.size = size;
        d.tint = tint;
        d.glow = glow;
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        out.push_back(d);
    };
    for (const Disasters::Nuke& n : x.nukes) {
        const glm::vec3 at = glm::mix(n.prev, n.pos, alpha_), way = glm::normalize(n.vel + glm::vec3(0, -6, 0));
        const glm::quat q = glm::rotation(glm::vec3(0, 1, 0), way);
        item(MeshId::Cylinder, at, q, {0.9f, 2.2f, 0.9f}, {0.24f, 0.27f, 0.14f});
        item(MeshId::Sphere, at + way * 1.1f, q, {0.9f, 1.1f, 0.9f}, {0.62f, 0.05f, 0.03f});
        for (float a : {0.0f, 1.5707963f}) item(MeshId::Box, at - way * 1.35f, q * glm::angleAxis(a, glm::vec3(0, 1, 0)), {1.5f, 0.7f, 0.06f}, {0.12f, 0.13f, 0.10f});
    }
    for (glm::vec3 s : x.scars) {                            // burnt ground, darkest in the middle
        const float grown = x.clouds.empty() ? 1.0f : std::min(1.0f, x.clouds.back().age * 1.5f);
        if (glm::distance(s, eye) < 420) for (int i = 0; i < 3; ++i) {
            const float r = Disasters::kFireball * (0.95f - 0.27f * static_cast<float>(i)) * grown;
            item(MeshId::Cylinder, s + glm::vec3(0, 0.128f + 0.012f * static_cast<float>(i), 0), {1, 0, 0, 0}, {2 * r, 0.02f, 2 * r}, glm::vec3(0.075f - 0.022f * static_cast<float>(i))), out.back().wear = -1;      // not over the crater
        }
    }
    for (const Disasters::Cloud& c : x.clouds) {
        const float a = c.age, end = std::clamp((Disasters::kCloud - a) / 16, 0.0f, 1.0f), ease = 1 - std::exp(-a / 6.5f);
        const float hot = std::exp(-a / 3.2f), rise = 12 + 126 * ease, cap = 17 + 43 * ease;
        auto fr = [](float v) { return v - std::floor(v); };
        auto puff = [&](glm::vec3 at, float size, glm::vec3 colour, float alpha, float turn) { if (alpha > 0.01f) dust.push_back({at, size, {colour, alpha * end}, turn}); };
        if (a < 1.6f) {                                      // the fireball itself
            const float r = 7 + 34 * (1 - std::exp(-a * 3.5f));
            item(MeshId::Sphere, c.at + glm::vec3(0, r * 0.35f, 0), {1, 0, 0, 0}, glm::vec3(r * 1.7f * std::min(1.0f, (1.6f - a) * 2.0f)), {1.0f, 0.72f, 0.36f}, 60 * std::exp(-a * 1.2f));
        }
        const glm::vec3 smoke(0.30f, 0.26f, 0.23f), fire(5.0f, 1.7f, 0.35f);
        // The cap: a ring that rolls over itself.
        for (int i = 0; i < 170; ++i) {
            const float k = static_cast<float>(i), round = k * 2.399963f, roll = fr(k * 0.7549f) * 6.2831853f + a * 0.8f, thick = cap * 0.42f;
            const float out2 = cap * 0.62f + std::cos(roll) * thick, up = std::sin(roll) * thick * 0.85f;
            const float heat = std::clamp(hot * (1.25f - 0.5f * std::sin(roll)), 0.0f, 1.0f);
            puff(c.at + glm::vec3(std::cos(round) * out2, rise + up, std::sin(round) * out2), cap * (0.44f + 0.22f * fr(k * 0.37f)), glm::mix(smoke * (0.85f + 0.55f * std::sin(roll) + 0.25f * (fr(k * 0.43f) - 0.5f)), fire * (0.4f + hot), heat), 0.80f * std::min(1.0f, a * 1.5f), round + a * 0.1f);
        }
        for (int i = 0; i < 60; ++i) {                       // and its domed top
            const float k = static_cast<float>(i), round = k * 2.399963f, r = cap * 0.70f * std::sqrt((k + 0.5f) / 60), dome = 0.30f + 0.28f * (1 - r / cap);
            puff(c.at + glm::vec3(std::cos(round) * r, rise + cap * dome, std::sin(round) * r), cap * (0.42f + 0.2f * fr(k * 0.37f)), glm::mix(smoke * (1.2f + 0.3f * fr(k * 0.43f)), fire * 0.5f, hot * 0.6f), 0.75f * std::min(1.0f, a * 1.5f), round);
        }
        for (int i = 0; i < 64; ++i) {                       // the stem, drawn up into it
            const float k = static_cast<float>(i), h = fr(k / 64 + a * 0.05f), round = k * 2.399963f + a * 0.25f;
            const float r = 5 + 6 * std::pow(1 - h, 3.0f) * (1 + ease) + 5 * h * h, heat = hot * h;
            puff(c.at + glm::vec3(std::cos(round) * r * 0.6f, h * rise, std::sin(round) * r * 0.6f), r * 1.9f, glm::mix(smoke * (0.75f + 0.35f * fr(k * 0.43f)), fire * 0.4f, heat), 0.72f * std::min(1.0f, a), round);
        }
        const float ring = std::min(Disasters::kWave * 1.05f, 8 + a * Disasters::kWaveSpeed), fade = std::clamp(1.4f - a / 5, 0.0f, 1.0f);
        if (fade > 0) for (int i = 0; i < 84; ++i) {         // the wall of dust that runs along the ground
            const float k = static_cast<float>(i), round = k * 6.2831853f / 84, r = ring - 7 * fr(k * 0.618f);
            puff(c.at + glm::vec3(std::cos(round) * r, 2.5f + 4 * fr(k * 0.37f), std::sin(round) * r), 9 + 0.05f * ring, {0.50f, 0.45f, 0.38f}, 0.50f * fade, round);
        }
        for (int i = 0; i < 50; ++i) {                       // what stays on the ground
            const float k = static_cast<float>(i), round = k * 2.399963f, r = (18 + 34 * ease) * std::sqrt((k + 0.5f) / 50);
            puff(c.at + glm::vec3(std::cos(round) * r, 2 + 4 * fr(k * 0.61f), std::sin(round) * r), 15, smoke * 0.9f, 0.42f * std::min(1.0f, a * 0.7f) * std::clamp(1.6f - a / 22, 0.0f, 1.0f), round + a * 0.05f);
        }
    }
}

void App::drawFlash(const std::vector<Disasters::Cloud>& clouds, glm::vec3 eye) {
    float white = 0;
    for (const Disasters::Cloud& c : clouds) white = std::max(white, std::min(0.92f, 1.15f * std::exp(-c.age * 1.7f)) * std::clamp(1.25f - glm::distance(c.at, eye) / 700, 0.15f, 1.0f));
    if (white > 0.01f) ImGui::GetForegroundDrawList()->AddRectFilled({0, 0}, ImGui::GetIO().DisplaySize, ImGui::ColorConvertFloat4ToU32({1.0f, 0.97f, 0.90f, white}));
}

void App::hearDisasters() {
    const glm::vec3 me = player_->eye(1);
    for (const Disasters::Nuke& n : disasters_->nukes()) if (n.vel.y < 0) sound_.hum(Loop::Booster, n.pos, 0.45f, 0.5f + 0.012f * -n.vel.y, 40.0f);
    if (const size_t n = disasters_->clouds().size(); n != clouds_) {
        if (n > clouds_) {                                   // much deeper and longer than any other bang
            const glm::vec3 at = disasters_->clouds().back().at;
            sound_.play(Snd::Blast, at, 1.6f, 0.42f, 260);
            sound_.play(Snd::Thunder, at, 1.3f, 0.45f, 260);
            sound_.play(Snd::Thunder, me, 0.8f, 0.60f, 100);
        }
        clouds_ = n;
    }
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
