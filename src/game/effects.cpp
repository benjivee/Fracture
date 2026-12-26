#include "game/effects.h"
#include <algorithm>

namespace fr {
static glm::vec3 dustColor(MaterialId m) {
    switch (m) {
    case MaterialId::Brick: return {0.42f, 0.22f, 0.16f};
    case MaterialId::Wood: return {0.42f, 0.32f, 0.20f};
    case MaterialId::Glass: return {0.55f, 0.62f, 0.62f};
    case MaterialId::Steel: return {0.25f, 0.24f, 0.23f};
    default: return {0.46f, 0.44f, 0.41f};
    }
}

void Effects::add(const Puff& p) {
    if (log) log->push_back({Cue::Puff, static_cast<int>(p.mat), p.count, p.blast, p.at, p.speed, p.size});
    if (p.blast) burst(p.at, p.size);
    const bool powder = p.mat == MaterialId::Concrete || p.mat == MaterialId::Brick || p.mat == MaterialId::Stone;
    const int clouds = powder ? std::clamp(p.count / 5, 1, 5) : p.mat == MaterialId::Wood && p.count > 8 ? 1 : 0;
    for (int i = 0; i < clouds && static_cast<int>(smoke_.size()) < maxDust; ++i) {
        const float s = p.size * random(0.8f, 1.5f);
        const glm::vec3 off(random(-1, 1), random(-0.4f, 0.8f), random(-1, 1));
        const float big = std::max(0.0f, p.size - 1);        // the clouds of a collapse hang in the air for a while
        smoke_.push_back({p.at + off * p.size * 0.5f, p.speed * 0.5f + off * 0.5f, s, s * random(0.5f, 0.9f) / (1 + 0.5f * big), 0, random(1.6f, 3.6f) * (1 + big), random(0, 6.28f), glm::vec4(dustColor(p.mat), random(0.35f, 0.6f) * (1 + 0.45f * std::min(big, 1.0f)))});
    }
    for (int i = 0; i < p.count && static_cast<int>(crumbs_.size()) < maxCrumbs; ++i) {
        const glm::vec3 off(random(-1, 1), random(-0.5f, 1), random(-1, 1));
        crumbs_.push_back({p.at + off * p.size * 0.4f, p.speed + off * 1.6f, glm::normalize(glm::quat(random(-1, 1), random(-1, 1), random(-1, 1), 1)), off * 9.0f,
                           random(0.018f, 0.055f), 0, random(1.5f, 4.0f), p.mat, false});
    }
}

void Effects::spark(glm::vec3 at) {
    if (log) log->push_back({Cue::Spark, 0, 0, false, at});
    for (int i = 0; i < 2 && static_cast<int>(crumbs_.size()) < maxCrumbs; ++i)
        crumbs_.push_back({at, {random(-2, 2), random(0.5f, 3), random(-2, 2)}, {1, 0, 0, 0}, glm::vec3(0), random(0.010f, 0.018f), 0, random(0.2f, 0.6f), MaterialId::Steel, true});
}

void Effects::flame(glm::vec3 at, glm::vec3 speed, float size) {
    if (log) log->push_back({Cue::Flame, 0, 0, false, at, speed, size});
    if (static_cast<int>(smoke_.size()) > maxFlames) return;
    smoke_.push_back({at, speed + glm::vec3(random(-0.3f, 0.3f), random(1.2f, 2.4f), random(-0.3f, 0.3f)), size * random(0.8f, 1.3f), -size * 0.6f, 0, random(0.5f, 1.0f), random(0, 6.28f), {random(5, 8), random(1.6f, 2.6f), 0.35f, 0.75f}});
    if (random(0, 1) < 0.16f) smoke_.push_back({at + glm::vec3(0, size, 0), glm::vec3(random(-0.3f, 0.3f), random(1.5f, 2.5f), random(-0.3f, 0.3f)), size, size * 0.7f, 0, random(1.8f, 3.2f), random(0, 6.28f), {0.05f, 0.05f, 0.05f, 0.45f}});
}
void Effects::smoke(glm::vec3 at, glm::vec3 speed, float size, glm::vec4 color, float life) {
    if (log) log->push_back({Cue::Smoke, 0, 0, false, at, speed, size, life, color});
    if (static_cast<int>(smoke_.size()) > maxFlames) return;
    smoke_.push_back({at, speed, size * random(0.8f, 1.2f), size * 1.2f, 0, life * random(0.8f, 1.2f), random(0, 6.28f), color});
}

void Effects::flash(glm::vec3 at, float size) {
    if (log) log->push_back({Cue::Flash, 0, 0, false, at, glm::vec3(0), size});
    burst(at, size);
}
void Effects::repeat(const Cue& c) {
    switch (c.kind) {
    case Cue::Puff: add({c.at, c.speed, c.size, c.count, static_cast<MaterialId>(c.what), c.blast}); break;
    case Cue::Spark: spark(c.at); break;
    case Cue::Flash: flash(c.at, c.size); break;
    case Cue::Flame: flame(c.at, c.speed, c.size); break;
    case Cue::Smoke: smoke(c.at, c.speed, c.size, c.color, c.life); break;
    case Cue::Note: case Cue::Hum: break;                    // for the ear
    }
}

void Effects::burst(glm::vec3 at, float size) {
    for (int i = 0; i < 7; ++i)
        smoke_.push_back({at + glm::vec3(random(-1, 1), random(-0.5f, 1), random(-1, 1)) * size * 0.3f, glm::vec3(0, 1, 0), size * random(0.6f, 1.2f), size * 6, 0, random(0.12f, 0.25f), random(0, 6.28f), {14, 6.5f, 2.2f, 0.9f}});
    for (int i = 0; i < 8; ++i)
        smoke_.push_back({at + glm::vec3(random(-1, 1), random(0, 1), random(-1, 1)) * size * 0.6f, glm::vec3(random(-1, 1), random(0.8f, 2.2f), random(-1, 1)), size * 1.2f, size * 1.1f, 0, random(2.5f, 5), random(0, 6.28f), {0.16f, 0.15f, 0.14f, 0.6f}});
}

void Effects::step(float dt, float gravity) {
    for (Smoke& s : smoke_) { s.age += dt; s.pos += s.vel * dt; s.vel *= std::max(0.0f, 1 - 1.6f * dt); s.size += s.grow * dt; s.turn += 0.15f * dt; }
    for (Crumb& c : crumbs_) {
        c.age += dt;
        c.vel.y -= gravity * dt;
        c.pos += c.vel * dt;
        c.rot = glm::normalize(c.rot * glm::quat(1, c.spin.x * dt * 0.5f, c.spin.y * dt * 0.5f, c.spin.z * dt * 0.5f));
        if (c.pos.y < c.size * 0.4f) {
            c.pos.y = c.size * 0.4f;
            c.vel = {c.vel.x * 0.5f, -c.vel.y * 0.25f, c.vel.z * 0.5f};
            c.spin *= 0.4f;
        }
    }
    std::erase_if(smoke_, [](const Smoke& s) { return s.age >= s.life; });
    std::erase_if(crumbs_, [](const Crumb& c) { return c.age >= c.life; });
}

void Effects::collect(std::vector<DrawItem>& items, std::vector<Dust>& dust, glm::vec3 camera) const {
    for (const Crumb& c : crumbs_) {
        DrawItem d;
        d.mesh = MeshId::Rock;
        d.pos = c.pos;
        d.rot = c.rot;
        d.size = glm::vec3(c.size) * std::min(1.0f, (c.life - c.age) * 4);
        d.surface = static_cast<int>(c.mat == MaterialId::Brick ? Surface::Clay : static_cast<Surface>(c.mat));
        d.tint = c.hot ? glm::vec3(2.5f, 1.2f, 0.4f) : glm::vec3(c.mat == MaterialId::Glass ? 1.4f : 1.0f);
        if (c.hot) d.glow = 30;
        items.push_back(d);
    }
    for (const Smoke& s : smoke_) {
        const float t = s.age / s.life;
        dust.push_back({s.pos, s.size, {glm::vec3(s.color), s.color.a * std::min(1.0f, s.age * 12) * (1 - t) * (1 - t)}, s.turn});
    }
    std::sort(dust.begin(), dust.end(), [&](const Dust& a, const Dust& b) { return glm::distance(a.pos, camera) > glm::distance(b.pos, camera); });
}
} // namespace fr
