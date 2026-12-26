#include "game/disasters.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep;
constexpr float kCore = 9, kReach = 34;                      // of the tornado: where it is strongest, and how far it pulls
constexpr float kQuakeReach = 95;
constexpr int kPlenty = 2200;                                // with so much falling already, the ground waits before it brings down more
float flat(glm::vec3 v) { return std::hypot(v.x, v.z); }
}

std::string Disasters::start(Kind k, glm::vec3 target, glm::vec3 player) {
    switch (k) {
    case Kind::Tornado: {
        // It touches down beside the target, on the far side from the player, and then crosses it.
        glm::vec3 away = target - player;
        away.y = 0;
        away = glm::length(away) > 1 ? glm::normalize(away) : glm::vec3(0, 0, -1);
        const glm::vec3 side(-away.z, 0, away.x);
        tornado_ = Tornado{{target.x, 0, target.z}, {target.x, 0, target.z}, 60, 0, {}};
        tornado_->at += away * 14.0f + side * (random() < 0.5f ? 38.0f : -38.0f);
        return "Tornado! It goes from building to building for a minute";
    }
    case Kind::Quake:
        quake_ = Quake{{target.x, 0, target.z}, 16, 0};
        return "Earthquake!";
    case Kind::Meteor: case Kind::Shower: {
        if (meteors_.size() > 12) return "There are plenty on the way";
        const int n = k == Kind::Meteor ? 1 : 12;
        for (int i = 0; i < n; ++i) {
            const float a = random() * 6.2831853f, r = n == 1 ? 0 : 50 * std::sqrt(random());
            const glm::vec3 to = target + glm::vec3(std::cos(a) * r, 0, std::sin(a) * r);
            glm::vec3 from = target - player;                // it comes in over the target towards the player, so that it can be seen
            from.y = 0;
            from = glm::length(from) > 1 ? glm::normalize(from) : glm::vec3(0, 0, -1);
            const glm::vec3 dir = glm::normalize(glm::vec3(-from.x * 0.55f - from.z * 0.30f, -1, -from.z * 0.55f + from.x * 0.30f));
            Meteor m;
            m.size = n == 1 ? 4.0f : 1.0f + 0.9f * random();
            m.vel = dir * 85.0f;
            m.pos = m.prev = to - dir * 330.0f;
            m.wait = n == 1 ? 0 : 0.65f * static_cast<float>(i) + 0.4f * random();
            meteors_.push_back(m);
        }
        return n == 1 ? "A meteor is coming. Look up!" : "A meteor shower is coming";
    }
    default: return {};
    }
}

void Disasters::stop() {
    if (tornado_) tornado_->left = std::min(tornado_->left, 1.5f);
    if (quake_) quake_->left = std::min(quake_->left, 1.0f);
    std::erase_if(meteors_, [](const Meteor& m) { return m.wait > 0; });
}

void Disasters::clear() {
    tornado_.reset();
    quake_.reset();
    meteors_.clear();
    nukes_.clear();
    waves_.clear();
    clouds_.clear();
    scars_.clear();
    rest_ = 0;
    near_.clear();
    destruction_.still();
}

glm::vec3 Disasters::wind(glm::vec3 at) const {
    for (const Wave& w : waves_) {                           // a short gust as the wave of a nuclear bomb goes by
        const glm::vec3 v = at - w.at;
        const float d = std::max(1.0f, glm::length(v)), behind = w.reach - d;
        if (behind > 0 && behind < 22 && d < kWave) return v / d * std::min(46.0f, 1500 / d) + glm::vec3(0, 260 / d, 0);
    }
    if (!tornado_) return glm::vec3(0);
    const glm::vec3 v(at.x - tornado_->at.x, 0, at.z - tornado_->at.z);
    const float r = std::max(0.01f, glm::length(v));
    if (r > kReach * 1.6f || at.y > kFunnel) return glm::vec3(0);
    const glm::vec3 out = v / r, round(-out.z, 0, out.x);
    const float ring = r < kCore ? r / kCore : kCore / r, grown = std::min({1.0f, tornado_->age / 3, tornado_->left / 2});
    const float speed = 62 * std::sqrt(power) * grown * (r > kReach ? std::max(0.0f, 1 - (r - kReach) / (0.6f * kReach)) : 1.0f);
    const float high = at.y / kFunnel;
    // Round and round, in at the bottom, up in the middle and out at the top.
    return speed * (round * ring - out * (0.75f - 1.5f * high) * ring + glm::vec3(0, (r < kCore * 1.6f ? 1.0f : 0.3f * ring) * (1 - high), 0));
}

float Disasters::shaking(glm::vec3 at) const {
    float s = 0;
    if (quake_) s = std::min({1.0f, quake_->age / 2, quake_->left / 3}) * std::clamp(1.35f - flat(at - quake_->at) / kQuakeReach, 0.0f, 1.0f);
    for (const Wave& w : waves_) s = std::max(s, std::clamp(1.5f - flat(at - w.at) / 260, 0.0f, 1.0f));
    for (const Cloud& c : clouds_) s = std::max(s, 0.5f * std::clamp(1 - c.age / 7, 0.0f, 1.0f) * std::clamp(1.3f - flat(at - c.at) / 300, 0.0f, 1.0f));
    if (tornado_) s = std::max(s, 0.45f * std::clamp(1.2f - flat(at - tornado_->at) / 40, 0.0f, 1.0f));
    return s;
}

void Disasters::step() {
    ++tick_;
    if (tornado_) whirl();
    if (quake_) sway();
    if (!meteors_.empty()) fall();
    nuclear();
}

void Disasters::whirl() {
    Tornado& t = *tornado_;
    t.age += dt;
    if ((t.left -= dt) <= 0) { tornado_.reset(); near_.clear(); destruction_.still(); return; }
    // Slowly over the building it is at, faster on the way to the next one.
    const glm::vec3 way = t.goal - t.at;
    const float far = flat(way);
    if (far < 3) {
        int next = -1;
        float best = 1e9f;
        const auto& sites = destruction_.sites();
        for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
            const auto& s = sites[static_cast<size_t>(i)];
            const float d = flat(s.centre - t.at);
            if (s.small || s.standing < 20 || d < 12 || d > best || std::find(t.visited.begin(), t.visited.end(), i) != t.visited.end()) continue;
            best = d;
            next = i;
        }
        if (next >= 0) { t.visited.push_back(next); t.goal = {sites[static_cast<size_t>(next)].centre.x, 0, sites[static_cast<size_t>(next)].centre.z}; }
        else t.goal = t.at + glm::vec3(random() - 0.5f, 0, random() - 0.5f) * 60.0f;
    } else {
        const float weave = 0.5f * std::sin(t.age * 0.9f);
        const glm::vec3 d = way / far;
        t.at += glm::normalize(glm::vec3(d.x - d.z * weave, 0, d.z + d.x * weave)) * ((far < 16 ? 2.6f : 7.0f) * dt);
    }

    const auto& objects = physics_.objects();
    if (tick_ % 12 == 0) {
        near_.clear();
        const auto& spots = physics_.spots();
        for (ObjectId i = 0; i < spots.size(); ++i) if (std::abs(spots[i].pos.x - t.at.x) < kReach && std::abs(spots[i].pos.z - t.at.z) < kReach && spots[i].pos.y < kFunnel && objects[i].alive) near_.push_back(i);
        // The frame of a building leans with the wind that hits it.
        const auto& sites = destruction_.sites();
        for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
            const auto& s = sites[static_cast<size_t>(i)];
            if (s.small || !s.standing) continue;
            const glm::vec3 c(std::clamp(t.at.x, s.lo.x, s.hi.x), 0, std::clamp(t.at.z, s.lo.y, s.hi.y));
            const float d = flat(c - t.at);
            const float a = static_cast<float>(tick_) * 0.11f;
            destruction_.sway(i, d < 14 && physics_.movingCount() < kPlenty ? glm::vec2(std::cos(a), std::sin(a)) * (0.34f * power * (1 - d / 14)) : glm::vec2(0));
        }
    }
    if (near_.empty()) return;
    // Loose things are carried off. Standing ones are torn from what holds them, light and wide ones first.
    JPH::BodyInterface& bi = physics_.bodies();
    const float g = std::max(physics_.settings().gravity, 0.5f);
    for (ObjectId i : near_) {
        const Object* o = physics_.get(i);
        if (!o || !o->desc.dynamic) continue;
        const bool awake = bi.IsActive(o->body);
        if (!awake && (i + static_cast<ObjectId>(tick_)) % 20) continue;
        const glm::vec3 w = wind(o->curr.pos), v = w - toGlm(bi.GetLinearVelocity(o->body));
        const float speed = glm::length(v);
        if (glm::length(w) < 8 || speed < 1) continue;
        const glm::vec3 s = o->desc.size, d = glm::abs(glm::inverse(o->curr.rot) * (v / speed));
        const float side = d.x * s.y * s.z + d.y * s.x * s.z + d.z * s.x * s.y;
        glm::vec3 f = v * (6.0f * side * speed);             // the air is full of dirt and pushes harder than clean air
        const float most = 4.5f * o->mass * g * std::max(1.0f, std::sqrt(power));
        if (const float l = glm::length(f); l > most) f *= most / l;
        if (glm::length(f) < 0.5f * o->mass * g) continue;
        if (!awake) bi.ActivateBody(o->body);
        bi.AddForce(o->body, toJolt(f), toJolt(o->curr.pos));
    }
    if (physics_.movingCount() > kPlenty) return;
    for (int n = 0; n < 6; ++n) {
        const ObjectId i = near_[rng_() % near_.size()];
        const Object* o = physics_.get(i);
        if (!o || !destruction_.isStanding(i)) continue;
        const glm::vec3 w = wind(o->curr.pos);
        const float speed = glm::length(w);
        if (speed < 25) continue;
        const glm::vec3 s = o->desc.size;
        const float face = std::max({s.x * s.y, s.y * s.z, s.x * s.z}), press = 14 * speed * speed * power;       // pascals, with all that flies in it
        if (o->desc.mat == MaterialId::Glass) destruction_.hit(i, o->curr.pos, w / speed, 0.35f * speed * speed, 6);
        else if (!destruction_.pull(i, w / speed, press * face) && o->desc.mat != MaterialId::Steel && random() < 0.35f) destruction_.hit(i, o->curr.pos, w / speed, 5.0f * speed * speed * std::min(1.5f, power), 4);
    }
}

void Disasters::sway() {
    Quake& q = *quake_;
    q.age += dt;
    if ((q.left -= dt) <= 0) { quake_.reset(); destruction_.still(); return; }
    const float now = std::min({1.0f, q.age / 2, q.left / 3}) * power;
    const bool more = physics_.movingCount() < kPlenty;
    if (tick_ % 6 == 0) {
        const auto& sites = destruction_.sites();
        for (int i = 0; i < static_cast<int>(sites.size()); ++i) {
            const auto& s = sites[static_cast<size_t>(i)];
            if (!s.standing) continue;
            const float strong = std::clamp(1.35f - flat(s.centre - q.at) / kQuakeReach, 0.0f, 1.0f) * now;
            // Each building is pushed one way until the solver has seen what that does to it, and then another way.
            if (strong <= 0 || !more) { destruction_.sway(i, glm::vec2(0)); continue; }
            const float a = static_cast<float>(tick_) * 0.35f + static_cast<float>(i);
            destruction_.sway(i, glm::vec2(std::cos(a), std::sin(a * 1.3f)) * (0.42f * strong));
        }
    }
    // Everything loose jumps about.
    const auto& objects = physics_.objects();
    if (objects.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    static constexpr int kLook = 700;
    for (int n = 0; n < kLook; ++n) {
        const ObjectId i = static_cast<ObjectId>((static_cast<size_t>(tick_) * kLook + static_cast<size_t>(n)) % objects.size());
        const Object& o = objects[i];
        if (!o.alive || !o.desc.dynamic || o.shared || o.curr.pos.y > 60) continue;
        const float strong = std::clamp(1.35f - flat(o.curr.pos - q.at) / kQuakeReach, 0.0f, 1.0f) * now;
        if (strong < 0.1f || glm::length(toGlm(bi.GetLinearVelocity(o.body))) > 2) continue;
        bi.AddLinearVelocity(o.body, toJolt(glm::vec3(random() - 0.5f, 0.5f * random(), random() - 0.5f) * (3.2f * strong)));
    }
}

void Disasters::fall() {
    for (size_t i = 0; i < meteors_.size();) {
        Meteor& m = meteors_[i];
        if ((m.wait -= dt) > 0) { ++i; continue; }
        m.prev = m.pos;
        m.vel.y -= m.arc * dt;
        const glm::vec3 to = m.pos + m.vel * dt;
        const float way = glm::length(m.vel) * dt;
        const auto hit = physics_.raycast(m.pos, m.vel / glm::length(m.vel), way + m.size * 0.3f);
        const Object* o = hit ? physics_.get(hit->object) : nullptr;
        if (o && (o->desc.structural || o->desc.dynamic) && m.holes < 6) {
            // Straight through roofs and floors, a little slower each time.
            ++m.holes;
            const glm::vec3 at = hit->point;
            destruction_.explode(at, 0.35f * m.size * m.size * m.size * std::min(power, 3.0f), false, 4);
            m.vel *= 0.90f;
            m.pos = at + glm::normalize(m.vel) * std::min(way, 0.6f);
            ++i;
            continue;
        }
        if (hit || to.y < 0) {
            const Meteor done = m;
            const glm::vec3 at = hit ? hit->point : glm::vec3(to.x, 0, to.z);
            meteors_.erase(meteors_.begin() + static_cast<long>(i));
            land(done, at);
            continue;
        }
        m.pos = to;
        ++i;
    }
}

void Disasters::land(const Meteor& m, glm::vec3 at) {
    const float kg = 1.3f * m.size * m.size * m.size * power;
    destruction_.explode(at + glm::vec3(0, 0.5f, 0), kg, true);
    fire_.heatAround(at, 2.5f * m.size, 1.8f);
    // What is left of it: hot stones that fly up and stay.
    const int n = m.size > 3 ? 9 : 2;
    for (int i = 0; i < n; ++i) {
        ObjectDesc d;
        d.name = "Meteorite";
        d.shape = ShapeKind::Rock;
        d.mat = MaterialId::Stone;
        d.size = glm::vec3(m.size * (i ? 0.10f + 0.10f * random() : 0.36f));
        d.tint = {0.16f, 0.13f, 0.12f};
        const float a = random() * 6.2831853f;
        const glm::vec3 out(std::cos(a), 0, std::sin(a));
        d.at.pos = at + out * (i ? 1.0f + random() : 0.0f) + glm::vec3(0, d.size.y * 0.6f + 0.1f, 0);
        const ObjectId id = physics_.add(d, true);
        if (id != kNoObject && i) physics_.bodies().SetLinearVelocity(physics_.get(id)->body, toJolt(out * (4 + 7 * random()) + glm::vec3(0, 7 + 9 * random(), 0)));
    }
}
} // namespace fr
