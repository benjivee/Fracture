#include "game/weather.h"
#include "physics/climate.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float kAir = 1.2f * 2.2f;                          // kilograms a cubic metre, and more than twice that, so that you can see it
Weather::State aim(WeatherKind k) {
    switch (k) {                      //  cover dark   fog    rain snow wind  wet white
    case WeatherKind::Cloudy: return {0.75f, 0.20f, 0.06f, 0, 0, 4, 0, 0};
    case WeatherKind::Rain: return {0.95f, 0.45f, 0.16f, 0.6f, 0, 7, 1, 0};
    case WeatherKind::Storm: return {1.00f, 0.85f, 0.20f, 1.0f, 0, 17, 1, 0};
    case WeatherKind::Fog: return {0.85f, 0.10f, 1.00f, 0, 0, 1, 0.35f, 0};
    case WeatherKind::Snow: return {0.92f, 0.10f, 0.30f, 0, 1.0f, 4, 0, 1};
    default: return {0, 0, 0, 0, 0, 2, 0, 0};
    }
}
float towards(float v, float to, float step) { return v < to ? std::min(to, v + step) : std::max(to, v - step); }
} // namespace

void Weather::set(WeatherKind k, bool atOnce) {
    kind_ = k;
    left_ = 110 + 90 * random();
    next_ = 3 + 5 * random();
    if (atOnce) now_ = aim(k);
}

Weather::State Weather::here(glm::vec3 at) const {
    State s = now_;
    const float cold = climate::cold(at), dust = climate::dust(at), falls = std::max(s.rain, s.snow);
    // The mountain makes its own snow, a few flakes even on a clear day.
    s.snow = glm::mix(s.snow, std::max(falls, 0.10f), cold);
    s.rain *= 1 - glm::smoothstep(0.35f, 0.65f, cold);
    if (s.rain > 0.02f && s.snow <= s.rain) s.snow = std::min(s.snow, s.rain * 0.5f);
    s.rain *= 1 - 0.8f * dust;
    s.snow *= 1 - 0.8f * dust;
    s.fog += 0.10f * cold * s.cover;
    return s;
}

void Weather::clear() {
    set(WeatherKind::Clear, true);
    bolts_.clear();
    fresh_.clear();
    turn_ = 0.7f;
}

glm::vec3 Weather::wind(glm::vec3 at) const {
    const float t = static_cast<float>(time_), x = at.x * 0.02f, z = at.z * 0.02f;
    const float gust = 0.75f + 0.35f * std::sin(t * 0.7f + x) + 0.25f * std::sin(t * 1.9f + z * 1.7f) + 0.12f * std::sin(t * 4.3f + x * 3);
    const float high = 0.75f + 0.45f * std::min(1.0f, std::max(0.0f, at.y) / 60);                 // stronger above the roofs
    return glm::vec3(std::cos(turn_), 0, std::sin(turn_)) * (now_.wind * force * std::max(0.1f, gust) * high);
}

bool Weather::open(glm::vec3 at) const { return !physics_.raycast(at + glm::vec3(0, 0.3f, 0), {0, 1, 0}, 170); }

float Weather::flash() const {
    float f = 0;
    for (const Bolt& b : bolts_) f = std::max(f, (b.near ? 1.0f : 0.55f) * std::max(0.0f, 1 - b.age / 0.30f) * (std::fmod(b.age, 0.13f) < 0.08f ? 1.0f : 0.35f));
    return f;
}

glm::vec3 Weather::strike(glm::vec3 around, float reach) {
    glm::vec3 best = around;
    ObjectId hit = kNoObject;
    for (int i = 0; i < 9; ++i) {                            // of a few spots it takes the highest
        const float a = random() * 6.2831853f, r = reach * std::sqrt(random());
        const glm::vec3 from(around.x + std::cos(a) * r, 190, around.z + std::sin(a) * r);
        if (const auto h = physics_.raycast(from, {0, -1, 0}, 200); h && (hit == kNoObject || h->point.y > best.y)) { best = h->point; hit = h->object; }
    }
    bolts_.push_back({best});
    fresh_.push_back({best});
    if (hit != kNoObject && !calm) {
        destruction_.hit(hit, best, {0, -1, 0}, 26000, 2);
        fire_.heatAround(best, 2.5f, 1.4f);
    }
    return best;
}

// Air pushes on whatever is loose. Asleep things are looked at a few at a time, and woken when the wind can move them.
void Weather::blow() {
    if (calm || now_.wind * force < 5) return;
    JPH::BodyInterface& bi = physics_.bodies();
    const auto& all = physics_.objects();
    auto push = [&](const Object& o, bool wake) {
        const glm::vec3 w = wind(o.curr.pos), v = wake ? w : w - toGlm(bi.GetLinearVelocity(o.body));
        const float speed = glm::length(v);
        if (speed < 1) return;
        const glm::vec3 s = o.desc.size, d = glm::abs(glm::inverse(o.curr.rot) * (v / speed));
        const float side = d.x * s.y * s.z + d.y * s.x * s.z + d.z * s.x * s.y;               // what the wind sees of it
        const glm::vec3 f = v * (0.5f * kAir * 1.1f * side * speed);
        const float weight = o.mass * std::max(physics_.settings().gravity, 0.5f);
        if (wake) { if (glm::length(f) > 0.45f * weight) bi.ActivateBody(o.body); return; }
        bi.AddForce(o.body, toJolt(glm::length(f) > 4 * weight ? f * (4 * weight / glm::length(f)) : f), toJolt(o.curr.pos));
    };
    for (ObjectId i : physics_.movers()) if (const Object* o = physics_.get(i); o && o->desc.dynamic && bi.IsActive(o->body)) push(*o, false);
    for (int n = 0; n < 200 && !all.empty(); ++n) {
        look_ = (look_ + 1) % static_cast<ObjectId>(all.size());
        const Object& o = all[look_];
        if (o.alive && o.desc.dynamic && !o.shared && !bi.IsActive(o.body)) push(o, true);
    }
    // A real gale pushes windows in: only a pane that the wind can reach.
    if (tick_ % 6 || all.empty()) return;
    for (int n = 0; n < 40; ++n) {
        const ObjectId id = rng_() % static_cast<uint32_t>(all.size());
        const Object& o = all[id];
        if (!o.alive || o.desc.mat != MaterialId::Glass || !destruction_.isStanding(id)) continue;
        const glm::vec3 w = wind(o.curr.pos);
        const float speed = glm::length(w);
        if (speed < 30) return;
        const glm::vec3 d = w / speed;
        if (const auto h = physics_.raycast(o.curr.pos - d * 9.0f, d, 9.5f); h && h->object == id) { destruction_.hit(id, o.curr.pos, d, speed * speed * 1.6f, speed * 0.1f); return; }
    }
}

void Weather::soak() {
    if (now_.rain < 0.15f && now_.snow < 0.3f) return;
    const auto& flames = fire_.flames();
    if (flames.empty() || tick_ % 4) return;
    const Fire::Flame f = flames[static_cast<size_t>(tick_ / 4) % flames.size()];
    const Object* o = physics_.get(f.id);
    if (!o) return;
    const float turn = 4.0f * Physics::kStep * static_cast<float>(flames.size());       // seconds until this one is looked at again
    if (open(o->curr.pos + glm::vec3(0, glm::length(o->desc.size) * 0.5f, 0))) fire_.heat(f.id, -0.6f * turn * std::max(now_.rain, now_.snow * 0.5f));
}

void Weather::step(glm::vec3 around) {
    constexpr float dt = Physics::kStep;
    time_ += dt;
    ++tick_;
    const State to = aim(kind_);
    now_.cover = towards(now_.cover, to.cover, dt / 9);
    now_.dark = towards(now_.dark, to.dark, dt / 11);
    now_.fog = towards(now_.fog, to.fog, dt / 12);
    now_.wind = towards(now_.wind, to.wind, dt * 1.6f);
    const bool ready = now_.cover > 0.7f;                    // first the clouds, then the rain
    now_.rain = towards(now_.rain, ready ? to.rain : std::min(now_.rain, to.rain), dt / 6);
    now_.snow = towards(now_.snow, ready ? to.snow : std::min(now_.snow, to.snow), dt / 6);
    // Wet in a quarter of a minute, dry again in one and a half. Snow takes longer both ways.
    now_.wet = std::max(towards(now_.wet, std::max(to.wet > 0.9f ? now_.rain > 0.1f ? 1.0f : now_.wet : to.wet, 0.0f), dt / (now_.rain > 0.1f ? 15.0f : 90.0f)), 0.0f);
    now_.white = towards(now_.white, now_.snow > 0.1f ? 1.0f : to.white > 0 ? now_.white : 0.0f, dt / (now_.snow > 0.1f ? 30.0f : 45.0f));
    turn_ += dt * 0.03f * std::sin(static_cast<float>(time_) * 0.05f);

    if (changes && !calm && (left_ -= dt) <= 0) {
        const WeatherKind from = kind_;
        // Bad weather passes. A clear day turns into anything, more often into the milder kinds.
        const float r = random();
        set(from == WeatherKind::Storm ? WeatherKind::Rain : from == WeatherKind::Rain ? (r < 0.3f ? WeatherKind::Storm : WeatherKind::Cloudy)
            : from != WeatherKind::Clear && from != WeatherKind::Cloudy ? WeatherKind::Clear
            : r < 0.35f ? (from == WeatherKind::Clear ? WeatherKind::Cloudy : WeatherKind::Clear) : r < 0.65f ? WeatherKind::Rain : r < 0.78f ? WeatherKind::Storm : r < 0.9f ? WeatherKind::Fog : WeatherKind::Snow);
    }
    for (Bolt& b : bolts_) b.age += dt;
    std::erase_if(bolts_, [](const Bolt& b) { return b.age > 0.35f; });
    if (now_.dark > 0.75f && now_.rain > 0.5f && (next_ -= dt) <= 0) {
        next_ = 3 + 9 * random();
        if (random() < 0.45f) strike(around, 170);
        else {                                               // up in the clouds, far away
            const float a = random() * 6.2831853f;
            const Bolt b{around + glm::vec3(std::cos(a) * 400, 200, std::sin(a) * 400), 0, false};
            bolts_.push_back(b);
            fresh_.push_back(b);
        }
    }
    blow();
    soak();
}
} // namespace fr
