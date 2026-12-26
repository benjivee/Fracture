// How the guns, explosives, boosters, cables and fire look.
#include "game/app.h"
#include <algorithm>
#include <cmath>
#include <glm/gtx/quaternion.hpp>

namespace fr {
namespace {
DrawItem box(glm::vec3 pos, glm::quat rot, glm::vec3 size, float round, glm::vec3 tint, Surface s, float metallic = 0, float glow = 0) {
    DrawItem d;
    d.mesh = MeshId::SoftBox;
    d.pos = pos;
    d.rot = rot;
    d.size = size;
    d.bevel = std::min(round, std::min({size.x, size.y, size.z}) * 0.49f);
    d.surface = static_cast<int>(s);
    d.tint = tint;
    d.metallic = metallic;
    d.glow = glow;
    return d;
}
DrawItem rod(glm::vec3 a, glm::vec3 b, float wide, glm::vec3 tint, float glow = 0, bool metal = false) {
    const glm::vec3 v = b - a;
    const float n = std::max(glm::length(v), 1e-3f);
    DrawItem d;
    d.mesh = MeshId::Cylinder;
    d.pos = (a + b) * 0.5f;
    d.rot = glm::rotation(glm::vec3(0, 1, 0), v / n);
    d.size = {wide, n, wide};
    d.surface = static_cast<int>(metal ? Surface::Steel : Surface::PaintedSmooth);
    d.metallic = metal;
    d.tint = tint;
    d.glow = glow;
    return d;
}
const glm::vec3 kDark(0.06f, 0.065f, 0.07f), kOrange(0.85f, 0.42f, 0.04f), kSteel(0.45f);
} // namespace

// Flames where things burn, trails behind rockets and boosters, and what comes out of the nozzles.
// Which region the player walks into, golden gears picked up on the way, and what happens to the player in the water.
void App::explore(float dt) {
    regionTime_ += dt;
    const glm::vec3 p = player_->feet(1);
    if (const char* r = District::regionAt(p); std::string_view(r) != region_) { region_ = r; regionTime_ = 0; }
    if (const std::string s = district_->takeNews(); !s.empty()) { say(s); award("ship"); }
    if (player_->swimming()) award("swim");
    for (const Water::Splash& s : water_->takeSplashes()) {
        splashes_.push_back(s);
        for (int k = 0; k < 3 + static_cast<int>(9 * s.size); ++k) {
            const float a = static_cast<float>(k) * 2.4f;
            effects_.smoke(s.at + glm::vec3(std::cos(a), 0.1f, std::sin(a)) * s.size * 0.6f, glm::vec3(std::cos(a) * 1.4f, 3.0f + 3.0f * s.size, std::sin(a) * 1.4f), 0.25f + 0.5f * s.size, {0.85f, 0.92f, 0.95f, 0.5f}, 0.7f);
        }
    }
    if (const Garage::Vehicle* v = garage_->driven()) {
        if (v->flooded && messageTime_ <= 0) say("The engine is under water.  {E}  gets out");
        const float fast = std::abs(garage_->speed(*v));
        if (v->model->boat && v->grounded && fast > 2 && dt > 0) for (float side : {-0.8f, 0.8f}) effects_.smoke(garage_->place(*v, {-2.9f, 0.35f, side}, 1), garage_->rotation(*v, 1) * glm::vec3(-0.15f * fast, 0.4f, side), 0.35f + 0.02f * fast, {0.85f, 0.92f, 0.95f, 0.35f}, 0.9f);
    }
    const auto& finds = District::finds();
    for (int i = 0; i < static_cast<int>(finds.size()); ++i) {
        if (glm::distance(p + glm::vec3(0, 0.9f, 0), finds[static_cast<size_t>(i)]) > 1.7f || !started_ || !career_.found.insert(i).second) continue;
        toasts_.push_back("Golden gear " + std::to_string(career_.found.size()) + " of " + std::to_string(finds.size()));
        keep();
        if (career_.found.size() == finds.size()) award("gears");
    }
}

void App::drawFinds(std::vector<DrawItem>& out) const {
    const auto& finds = District::finds();
    for (int i = 0; i < static_cast<int>(finds.size()); ++i) {
        const glm::vec3 at = finds[static_cast<size_t>(i)] + glm::vec3(0, 0.08f * std::sin(clock_ * 2 + static_cast<float>(i)), 0);
        if (career_.found.count(i) || glm::distance(at, player_->eye(1)) > 90) continue;
        const glm::quat q = glm::angleAxis(clock_ * 1.4f, glm::vec3(0, 1, 0)) * glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0));
        DrawItem d;
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        d.tint = {1.0f, 0.66f, 0.12f};
        d.metallic = 0.6f;
        d.roughness = 0.4f;
        d.glow = 0.7f;
        d.mesh = MeshId::Cylinder;
        d.pos = at;
        d.rot = q;
        d.size = {0.40f, 0.10f, 0.40f};
        out.push_back(d);
        d.mesh = MeshId::Box;
        for (int k = 0; k < 4; ++k) {                        // eight teeth
            d.rot = q * glm::angleAxis(0.7853982f * static_cast<float>(k), glm::vec3(0, 1, 0));
            d.size = {0.56f, 0.09f, 0.10f};
            out.push_back(d);
        }
    }
}

// Lightning: a crooked line from the clouds, with a branch or two.
void App::drawBolts(std::vector<DrawItem>& out) const {
    for (const Weather::Bolt& b : weather_->bolts()) {
        if (!b.near || std::fmod(b.age, 0.13f) > 0.09f) continue;
        uint32_t seed = static_cast<uint32_t>(std::abs(b.at.x) * 97 + std::abs(b.at.z) * 53) + 7;
        auto random = [&] { seed = seed * 1664525u + 1013904223u; return static_cast<float>(seed >> 8) / 8388608.0f - 1; };
        const float thick = std::max(0.10f, glm::distance(player_->eye(1), b.at) * 0.0022f);      // can be seen from far away
        auto line = [&](glm::vec3 from, glm::vec3 to, int parts, float wide) {
            glm::vec3 a = from;
            const float step = glm::distance(from, to) / static_cast<float>(parts);
            for (int i = 1; i <= parts; ++i) {
                glm::vec3 c = glm::mix(from, to, static_cast<float>(i) / static_cast<float>(parts));
                if (i < parts) c += glm::vec3(random(), random() * 0.3f, random()) * step * 0.45f;
                DrawItem d;
                d.mesh = MeshId::Cylinder;
                d.pos = (a + c) * 0.5f;
                d.rot = glm::rotation(glm::vec3(0, 1, 0), glm::normalize(c - a));
                d.size = {wide, glm::distance(a, c) + wide * 0.5f, wide};
                d.surface = static_cast<int>(Surface::PaintedSmooth);
                d.tint = {0.72f, 0.80f, 1.0f};
                d.glow = 160;
                out.push_back(d);
                a = c;
            }
            return a;
        };
        const glm::vec3 top = b.at + glm::vec3(random() * 40, 175 - std::min(b.at.y, 120.0f) * 0.6f, random() * 40);
        line(top, b.at, 15, thick);
        for (int k = 0; k < 2; ++k) { const glm::vec3 from = glm::mix(top, b.at, 0.35f + 0.2f * static_cast<float>(k)); line(from, from + glm::vec3(random() * 40, -35, random() * 40), 6, thick * 0.55f); }
    }
}

void App::showFire(float dt) {
    if (dt <= 0) return;
    static uint32_t seed = 9;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    auto times = [&](float rate) { const float n = rate * dt; return static_cast<int>(n) + (random(0, 1) < n - std::floor(n)); };
    const glm::vec3 eye = player_->eye(1);
    const auto& flames = fire_->flames();
    if (!flames.empty()) for (int k = times(std::min(static_cast<float>(flames.size()) * 12, 260.0f)); k > 0; --k) {
        const auto& f = flames[static_cast<size_t>(random(0, 0.999f) * static_cast<float>(flames.size()))];
        const Object* o = physics_->get(f.id);
        if (!o || glm::distance(o->curr.pos, eye) > 120) continue;
        const glm::vec3 s = o->desc.size;
        const float strong = std::min({1.0f, f.age * 0.7f + 0.2f, (f.life - f.age) * 0.4f + 0.2f});
        effects_.flame(o->curr.pos + o->curr.rot * (s * glm::vec3(random(-0.5f, 0.5f), random(-0.5f, 0.5f), random(-0.5f, 0.5f))), {0, 0, 0}, (0.42f + 0.34f * std::min(1.5f, std::cbrt(s.x * s.y * s.z))) * strong);
    }
    for (const auto& r : arsenal_->rockets()) for (int k = times(r.bomb ? 15 : 70); k > 0; --k) effects_.smoke(r.pos - glm::normalize(r.vel) * random(0.3f, 1.0f), glm::vec3(random(-0.4f, 0.4f), 0.3f, random(-0.4f, 0.4f)), 0.22f, {0.5f, 0.5f, 0.5f, 0.45f}, 0.9f);
    for (const auto& b : arsenal_->boosters()) if (b.left > 0) if (const Object* o = physics_->get(b.on.on)) for (int k = times(26); k > 0; --k) effects_.flame(arsenal_->spot(b.on), o->curr.rot * b.dir * -9.0f, 0.24f);
    if (const auto s = arsenal_->spray()) {
        const glm::vec3 from = eye + player_->gaze(1).rot * glm::vec3(0.26f, -0.22f, -0.95f), aimed = glm::normalize(eye + *s * 9.0f - from);
        const bool fire = tool_ == Tool::Flame;
        for (int k = times(75); k > 0; --k) {
            const glm::vec3 v = aimed * random(9, 14) + glm::vec3(random(-1, 1), random(-0.6f, 1), random(-1, 1));
            if (fire) effects_.flame(from + aimed * random(0, 0.5f), v, 0.32f);
            else effects_.smoke(from + aimed * random(0, 0.5f), v, 0.24f, {0.85f, 0.88f, 0.90f, 0.5f}, 0.8f);
        }
    }
    if (const auto c = arsenal_->chip()) effects_.spark(*c);
    if (const auto c = arsenal_->beam()) effects_.spark(*c);
    if (const auto m = arsenal_->mark()) for (int k = times(30); k > 0; --k) effects_.smoke(*m, {random(-0.3f, 0.3f), 4, random(-0.3f, 0.3f)}, 0.35f, {0.9f, 0.08f, 0.04f, 0.6f}, 1.6f);
}

// Everything the arsenal has put into the world.
void App::drawArsenal(std::vector<DrawItem>& out) const {
    const bool blink = std::fmod(clock_, 0.4f) < 0.2f;
    for (const auto& c : arsenal_->cables()) {
        // A slack cable hangs through.
        const glm::vec3 a = arsenal_->spot(c.a, alpha_), b = arsenal_->spot(c.b, alpha_);
        const float d = glm::distance(a, b), slack = std::max(0.0f, c.length - d), sag = std::min(d * 0.25f, std::sqrt(slack * d * 0.375f));
        const int n = sag > 0.03f ? 8 : 1;
        glm::vec3 last = a;
        for (int i = 1; i <= n; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(n);
            const glm::vec3 p = glm::mix(a, b, t) - glm::vec3(0, sag * 4 * t * (1 - t), 0);
            out.push_back(rod(last, p, 0.05f, glm::vec3(0.35f), 0, true));
            last = p;
        }
        for (glm::vec3 p : {a, b}) out.push_back(box(p, {1, 0, 0, 0}, glm::vec3(0.16f), 0.03f, kOrange, Surface::PaintedSmooth));
        if (arsenal_->reeling()) out.back().glow = blink ? 4.0f : 0.5f;
    }
    if (arsenal_->first()) out.push_back(box(arsenal_->spot(*arsenal_->first(), alpha_), {1, 0, 0, 0}, glm::vec3(0.18f), 0.03f, kOrange, Surface::PaintedSmooth, 0, blink ? 4.0f : 0.5f));
    for (const auto& b : arsenal_->boosters()) if (const Object* o = physics_->get(b.on.on)) {
        const glm::vec3 dir = glm::slerp(o->prev.rot, o->curr.rot, alpha_) * b.dir, at = arsenal_->spot(b.on, alpha_);
        out.push_back(rod(at - dir * 0.62f, at - dir * 0.05f, 0.24f, {0.80f, 0.80f, 0.78f}));
        out.push_back(rod(at - dir * 0.16f, at, 0.28f, {0.75f, 0.10f, 0.03f}));
        out.push_back(rod(at - dir * 0.74f, at - dir * 0.60f, 0.17f, kDark, b.left > 0 ? 20.0f : 0));
        if (b.left > 0) out.back().tint = {1, 0.5f, 0.15f};
    }
    for (const auto& r : arsenal_->rockets()) {
        const glm::vec3 n = glm::normalize(r.vel);
        if (r.bomb) { out.push_back(rod(r.pos - n * 1.0f, r.pos, 0.34f, {0.12f, 0.14f, 0.10f})); continue; }
        out.push_back(rod(r.pos - n * 0.6f, r.pos, 0.12f, {0.20f, 0.24f, 0.14f}));
        out.push_back(rod(r.pos - n * 0.75f, r.pos - n * 0.6f, 0.09f, {1, 0.6f, 0.2f}, 40));
    }
    for (const auto& k : arsenal_->timers()) if (const Object* o = physics_->get(k.id); o && !k.touch) {
        // The light blinks faster towards the end.
        const float s = std::fmod(k.left, k.left < 1.2f ? 0.16f : 0.5f);
        const glm::quat q = glm::slerp(o->prev.rot, o->curr.rot, alpha_);
        out.push_back(box(glm::mix(o->prev.pos, o->curr.pos, alpha_) + q * glm::vec3(0, o->desc.size.y * 0.5f + 0.015f, 0), q, glm::vec3(0.05f), 0.02f, {1, 0.05f, 0.03f}, Surface::Plastic, 0, s < 0.08f ? 60.0f : 2.0f));
    }
    for (const auto& t : arsenal_->traces()) {
        const float len = glm::distance(t.a, t.b), w = (t.heavy ? 0.022f : 0.012f) * (1 - t.age / 0.1f);
        if (len > 0.5f) out.push_back(rod(glm::mix(t.a, t.b, 0.03f), t.b, w, {1, 0.75f, 0.35f}, 30));
    }
}

// The new tools in the hand. False for the older ones, which app.cpp draws.
bool App::handTool(std::vector<DrawItem>& out, glm::vec3 hand, glm::quat turn) const {
    const float kick = arsenal_->kick();
    hand += turn * glm::vec3(0, 0.03f * kick, 0.10f * kick);
    auto at = [&](float x, float y, float z) { return hand + turn * glm::vec3(x, y, z); };
    auto part = [&](glm::vec3 p, glm::vec3 size, float round, glm::vec3 tint, Surface s = Surface::Plastic, float metal = 0, float glow = 0) { out.push_back(box(at(p.x, p.y, p.z), turn, size, round, tint, s, metal, glow)); };
    auto tube = [&](glm::vec3 a, glm::vec3 b, float wide, glm::vec3 tint, bool metal = true, float glow = 0) { out.push_back(rod(at(a.x, a.y, a.z), at(b.x, b.y, b.z), wide, tint, glow, metal)); };
    auto grip = [&](float z) { out.push_back(box(at(0, -0.10f, z), turn * glm::angleAxis(0.3f, glm::vec3(1, 0, 0)), {0.042f, 0.14f, 0.055f}, 0.016f, kDark, Surface::Plastic)); };
    const glm::vec3 wood(0.55f, 0.36f, 0.20f);
    switch (tool_) {
    case Tool::Scatter:
        for (float x : {-0.018f, 0.018f}) tube({x, 0.02f, 0}, {x, 0.02f, -0.52f}, 0.034f, kSteel);
        part({0, -0.012f, -0.24f}, {0.055f, 0.045f, 0.20f}, 0.015f, wood, Surface::Wood);
        part({0, -0.01f, 0.10f}, {0.055f, 0.085f, 0.24f}, 0.02f, wood, Surface::Wood);
        grip(0.06f);
        break;
    case Tool::Rifle:
        tube({0, 0.02f, 0}, {0, 0.02f, -0.75f}, 0.026f, kDark);
        part({0, 0, 0}, {0.055f, 0.085f, 0.40f}, 0.02f, {0.13f, 0.17f, 0.12f});
        tube({0, 0.085f, 0.05f}, {0, 0.085f, -0.16f}, 0.05f, kDark, false);
        grip(0.08f);
        break;
    case Tool::Rotary: {
        const float a0 = arsenal_->kick() > 0.1f ? clock_ * 40 : 0;
        for (int i = 0; i < 6; ++i) { const float a = a0 + 1.0472f * static_cast<float>(i), x = std::cos(a) * 0.034f, y = std::sin(a) * 0.034f; tube({x, y, -0.05f}, {x, y, -0.52f}, 0.022f, kSteel); }
        tube({0, 0, 0.14f}, {0, 0, -0.10f}, 0.13f, kDark, false);
        tube({0, 0, -0.44f}, {0, 0, -0.47f}, 0.10f, kDark, false);
        part({0, 0.10f, 0.02f}, {0.03f, 0.03f, 0.20f}, 0.012f, kOrange);
        break;
    }
    case Tool::Cannon:
        tube({0, 0, 0.12f}, {0, 0, -0.42f}, 0.17f, {0.16f, 0.17f, 0.18f}, false);
        tube({0, 0, -0.38f}, {0, 0, -0.45f}, 0.20f, kOrange, false);
        grip(0.06f);
        break;
    case Tool::Rocket:
        tube({0, 0.05f, 0.30f}, {0, 0.05f, -0.50f}, 0.13f, {0.20f, 0.24f, 0.14f}, false);
        tube({0, 0.05f, -0.46f}, {0, 0.05f, -0.52f}, 0.16f, kDark, false);
        part({-0.09f, 0.10f, -0.10f}, {0.04f, 0.06f, 0.10f}, 0.012f, kDark);
        grip(0);
        break;
    case Tool::Grenade:
        tube({0, -0.02f, 0}, {0, 0.16f, 0}, 0.085f, {0.50f, 0.06f, 0.03f}, false);
        tube({0, 0.16f, 0}, {0, 0.20f, 0}, 0.045f, kSteel);
        break;
    case Tool::Pipe:
        tube({0, -0.08f, 0}, {0, 0.20f, 0}, 0.070f, {0.20f, 0.21f, 0.23f}, false);
        tube({0, 0.18f, 0}, {0, 0.24f, 0}, 0.095f, kDark, false);
        tube({0, -0.12f, 0}, {0, -0.06f, 0}, 0.095f, kDark, false);
        tube({0, 0.05f, 0}, {0, 0.08f, 0}, 0.074f, kOrange, false);
        break;
    case Tool::Bomb:
        part({-0.03f, 0.04f, 0}, {0.26f, 0.15f, 0.17f}, 0.02f, {0.10f, 0.11f, 0.12f}, Surface::PaintedSmooth);
        part({-0.03f, 0.125f, 0}, {0.09f, 0.02f, 0.06f}, 0.006f, {1, 0.10f, 0.03f}, Surface::Plastic, 0, std::fmod(clock_, 1.0f) < 0.5f ? 14.0f : 2.0f);
        break;
    case Tool::Nitro:
        tube({0, -0.06f, 0}, {0, 0.18f, 0}, 0.17f, {0.85f, 0.62f, 0.03f}, false);
        tube({0, 0.04f, 0}, {0, 0.08f, 0}, 0.176f, {0.05f, 0.05f, 0.05f}, false);
        break;
    case Tool::Strike:
        part({-0.03f, 0.05f, 0}, {0.09f, 0.18f, 0.04f}, 0.012f, {0.16f, 0.19f, 0.12f});
        part({-0.03f, 0.09f, 0.022f}, {0.065f, 0.05f, 0.006f}, 0.002f, {0.9f, 0.10f, 0.05f}, Surface::Plastic, 0, 3);
        tube({0, 0.14f, 0}, {0, 0.30f, 0}, 0.010f, kDark, false);
        break;
    case Tool::Drill: {
        const float s = arsenal_->chip() ? std::sin(clock_ * 120) * 0.02f : 0;
        part({0, 0, 0.02f}, {0.11f, 0.13f, 0.30f}, 0.03f, kOrange);
        tube({0, 0, -0.12f}, {0, 0, -0.26f}, 0.07f, kDark, false);
        tube({0, 0, -0.24f + s}, {0, 0, -0.58f + s}, 0.034f, glm::vec3(0.6f));
        break;
    }
    case Tool::Laser: {
        const glm::vec3 red(1, 0.10f, 0.05f);
        part({0, 0, 0}, {0.08f, 0.11f, 0.36f}, 0.025f, {0.82f, 0.82f, 0.80f});
        grip(0.07f);
        tube({0, 0.01f, -0.18f}, {0, 0.01f, -0.26f}, 0.04f, red, false, 14);
        if (const auto b = arsenal_->beam()) {
            out.push_back(rod(at(0, 0.01f, -0.26f), *b, 0.018f, red, 60));
            out.push_back(box(*b, turn, glm::vec3(0.09f), 0.044f, {1, 0.5f, 0.2f}, Surface::Plastic, 0, 60));
        }
        break;
    }
    case Tool::Flame: case Tool::Extinguisher: {
        const bool fire = tool_ == Tool::Flame;
        tube({0.03f, -0.08f, 0.10f}, {0.03f, 0.16f, 0.10f}, 0.13f, fire ? glm::vec3(0.75f, 0.30f, 0.03f) : glm::vec3(0.70f, 0.03f, 0.03f), false);
        tube({0, 0.04f, 0.04f}, {0, 0.04f, -0.40f}, 0.034f, kSteel);
        tube({0, 0.04f, -0.36f}, {0, 0.04f, -0.46f}, 0.06f, kDark, false);
        if (fire) part({0, 0.0f, -0.46f}, glm::vec3(0.03f), 0.014f, {1, 0.5f, 0.15f}, Surface::Plastic, 0, 40);
        break;
    }
    case Tool::Winch:
        tube({-0.06f, 0, -0.02f}, {0.06f, 0, -0.02f}, 0.16f, kDark, false);
        tube({-0.035f, 0, -0.02f}, {0.035f, 0, -0.02f}, 0.18f, glm::vec3(0.5f));
        part({0, 0.0f, -0.16f}, {0.04f, 0.05f, 0.16f}, 0.012f, kOrange);
        grip(0.08f);
        break;
    case Tool::Booster:
        tube({0, 0, 0.10f}, {0, 0, -0.26f}, 0.13f, {0.80f, 0.80f, 0.78f}, false);
        tube({0, 0, -0.22f}, {0, 0, -0.30f}, 0.15f, {0.75f, 0.10f, 0.03f}, false);
        tube({0, 0, 0.09f}, {0, 0, 0.16f}, 0.09f, kDark, false);
        break;
    default: return false;
    }
    return true;
}
} // namespace fr
