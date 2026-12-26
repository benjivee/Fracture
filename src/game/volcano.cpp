// The eruption of Fire Mountain. The lava is thick: it creeps down the gully (flow.h, with a lot of drag), sets alight what burns, pushes
// over what does not, cools from its edges, and in the end lies there as black rock that can be walked on.
#include "game/slides.h"
#include "destruction/fire.h"
#include "game/disasters.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep, kLakeTop = land::kPit + 1.6f;                                  // the lake in the crater that is always there
constexpr int kEvery = 6;                                                                           // steps between two looks at the heat
constexpr int kPatch = 5000000;                                                                     // numbers of the pieces of new rock, far from those of the craters
constexpr int kPieces = 14;                                                                         // squares along one side of such a piece
}

void Slides::mountain() {
    rock.assign(lava.bed.size(), 0.0f);
    heat.assign(lava.bed.size(), 0.0f);
    crater_.assign(lava.bed.size(), 0);
    for (int j = 0; j < lava.h; ++j) for (int i = 0; i < lava.w; ++i) {
        const size_t c = lava.cell(i, j);
        const glm::vec2 p = lava.middle(i, j);
        slope.bed[c] = land::height(p);
        if (glm::distance(p, land::kCrater) < land::kRim) crater_[c] = 1;
    }
    cold();
    asleep = packLava();
}

// Everything as it was before the first eruption.
void Slides::cold() {
    fire_ = -1;
    std::fill(rock.begin(), rock.end(), 0.0f);
    std::fill(heat.begin(), heat.end(), 0.0f);
    lava.bed = slope.bed;
    for (size_t c = 0; c < lava.deep.size(); ++c) {
        lava.deep[c] = crater_[c] ? std::max(0.0f, kLakeTop - lava.bed[c]) : 0.0f;
        if (lava.deep[c] > 0) heat[c] = 0.92f;
    }
    lava.still();
    nearLava_.clear();
    ++lavaVersion;
}

std::string Slides::erupt() {
    if (erupting()) return "Fire Mountain is erupting already";
    // What lies there from the last time is part of the mountain now.
    for (size_t c = 0; c < lava.deep.size(); ++c) if (!crater_[c]) { rock[c] += lava.deep[c]; lava.bed[c] = slope.bed[c] + rock[c]; lava.deep[c] = 0; heat[c] = 0; }
    lava.still();
    lava.awake = true;
    fire_ = 0;
    ++lavaVersion;
    return "The ground shakes at Fire Mountain. It is going to erupt!";
}

void Slides::quiet() { if (erupting()) fire_ = std::max(fire_, kPours); }

float Slides::hot(glm::vec3 feet) const {
    const auto c = lava.find({feet.x, feet.z});
    if (!c || lava.deep[*c] < 0.12f || feet.y > lava.bed[*c] + lava.deep[*c] + 0.15f) return 0;
    return heat[*c];
}
float Slides::rockAt(glm::vec2 p) const { const auto c = lava.find(p); return c ? rock[*c] + lava.deep[*c] : 0; }

// Where the lava ends soonest, seen from here.
glm::vec3 Slides::wayOut(glm::vec3 feet) const {
    for (float r = 3; r < 60; r += 3) for (int k = 0; k < 16; ++k) {
        const float a = static_cast<float>(k) * 0.3926991f;
        const glm::vec3 way(std::cos(a), 0, std::sin(a));
        if (hot(feet + way * r) <= 0 && land::height({feet.x + way.x * r, feet.z + way.z * r}) < feet.y + 4) return way;
    }
    return {1, 0, 0};
}

// Depth of rock and lava together in tenths of a metre, then how hot each square is, and at last how long the mountain has been erupting, in half seconds.
std::vector<uint8_t> Slides::packLava() const {
    std::vector<uint8_t> out(lava.deep.size() * 2 + 1);
    for (size_t c = 0; c < lava.deep.size(); ++c) {
        const float d = rock[c] + lava.deep[c];
        out[c] = static_cast<uint8_t>(std::clamp(d * 10 + 0.5f, d > 0.05f ? 1.0f : 0.0f, 255.0f));
        out[c + lava.deep.size()] = static_cast<uint8_t>(std::clamp(heat[c] * 255, 0.0f, 255.0f));
    }
    out.back() = fire_ < 0 ? 0 : static_cast<uint8_t>(1 + fire_ * 2);
    return out;
}

void Slides::burn() {
    const float before = fire_;
    fire_ += dt;
    auto random = [&] { return this->random(); };
    // Rocks fly from the crater. Some come down in the village.
    auto toss = [&](float size) {
        if (!sky) return;
        const bool far = random() < 0.35f;
        const float a = random() * 6.2831853f, r = 35 + 85 * random();
        const glm::vec2 to = far ? glm::vec2(310 + 130 * random(), -455 + 115 * random()) : land::kCrater + r * glm::vec2(std::cos(a), std::sin(a));
        const glm::vec3 from(land::kCrater.x, land::kTop + 1, land::kCrater.y);
        const float time = far ? 6.5f + random() : 4.5f + 2 * random(), fall = (from.y - land::height(to)) / time;
        sky->toss(from, {(to.x - from.x) / time, 0.5f * 9.81f * time - fall, (to.y - from.z) / time}, size);
    };
    if (before < kBlast && fire_ >= kBlast) { news_ = "Fire Mountain erupts! The lava runs towards Cinder Village"; for (int i = 0; i < 9; ++i) toss(0.9f + 0.8f * random()); }
    if (fire_ > kBlast && fire_ < kPours && random() < 0.7f * dt) for (int i = 0; i < 2; ++i) toss(0.6f + 0.7f * random());

    if (tick_ % 2 == 0) {
        if (fire_ > kBlast && fire_ < kPours) for (int j = 0; j < lava.h; ++j) for (int i = 0; i < lava.w; ++i) if (glm::distance(lava.middle(i, j), land::kCrater) < land::kCraterFloor) {
            const size_t c = lava.cell(i, j);
            lava.deep[c] += kRises * std::min(1.0f, (fire_ - kBlast) * 0.4f) * 2 * dt;
            heat[c] = 1;
        }
        lava.run(2 * dt, 9.81f);
        ++lavaVersion;
    }
    if (tick_ % kEvery == 0) {
        // The heat goes along with the lava. What is thin or lies still cools first, and cold lava hardly moves.
        const float step = kEvery * dt, late = glm::smoothstep(kPours, kCold - 8, fire_);
        std::vector<float> now = heat;
        for (int j = 0; j < lava.h; ++j) for (int i = 0; i < lava.w; ++i) {
            const size_t c = lava.cell(i, j);
            const float d = lava.deep[c];
            if (d < 0.02f) { now[c] = 0; continue; }
            if (crater_[c] && fire_ > kPours) { now[c] = std::max(0.92f, heat[c] - 0.02f * step); continue; }
            const glm::vec2 v = lava.velocity(c);
            const float fast = glm::length(v);
            if (heat[c] <= 0) {                              // it has only just got here
                for (glm::ivec2 o : {glm::ivec2(1, 0), {-1, 0}, {0, 1}, {0, -1}}) if (i + o.x >= 0 && j + o.y >= 0 && i + o.x < lava.w && j + o.y < lava.h) now[c] = std::max(now[c], heat[lava.cell(i + o.x, j + o.y)]);
            } else if (fast > 0.05f) if (const auto from = lava.find(lava.middle(i, j) - v / fast * lava.step)) now[c] += (std::max(heat[*from], heat[c] * 0.98f) - heat[c]) * std::min(1.0f, fast * step / lava.step);
            const float loses = (0.004f + 0.05f * late) * (1 + 0.5f / (0.3f + d)) * (fast < 0.3f ? 1.5f : 0.7f);
            now[c] = std::max(0.02f, now[c] - loses * step);
        }
        heat = std::move(now);
        for (size_t c = 0; c < heat.size(); ++c) { const float cool = 1 - heat[c]; lava.rough[c] = 0.25f * cool * cool; }
    }
    press(lava, nearLava_);
    scorch();
    if (fire_ > kCold) {
        for (size_t c = 0; c < heat.size(); ++c) if (!crater_[c]) heat[c] = 0; else if (lava.deep[c] > 0) heat[c] = 0.92f;
        lava.still();
        fire_ = -1;
        nearLava_.clear();
        harden();
        ++lavaVersion;
        news_ = "The lava has cooled down to rock";
    }
}

// What the lava touches: wood, rubber and plastic burn, loose things drift on it.
void Slides::scorch() {
    if (nearLava_.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    for (int n = 0; n < 60; ++n) {
        const ObjectId i = nearLava_[rng_() % nearLava_.size()];
        const Object* o = physics_.get(i);
        if (!o) continue;
        const glm::vec3 at = o->curr.pos;
        const auto c = lava.find({at.x, at.z});
        if (!c || lava.deep[*c] < 0.1f || heat[*c] < 0.3f) continue;
        const float top = lava.bed[*c] + lava.deep[*c], half = 0.5f * std::max({o->desc.size.x, o->desc.size.y, o->desc.size.z});
        if (at.y - half > top + 0.3f) continue;
        if (fire && Fire::ease(o->desc.mat) > 0) fire->heat(i, 0.5f);
        if (!o->desc.dynamic || o->shared) continue;
        const glm::vec2 v = lava.velocity(*c);
        bi.ActivateBody(o->body);
        const glm::vec3 was = toGlm(bi.GetLinearVelocity(o->body)), want(v.x, std::clamp((top - at.y) * 1.5f, -0.5f, 1.6f), v.y);
        bi.SetLinearVelocity(o->body, toJolt(glm::mix(was, want, 0.5f)));
    }
}

// The cold lava becomes ground.
void Slides::harden() {
    ObjectId as = kNoObject;
    const auto& all = physics_.objects();
    for (ObjectId i = 0; i < all.size() && as == kNoObject; ++i) if (all[i].alive && all[i].desc.shape == ShapeKind::Land && all[i].desc.cell == land::Volcano) as = i;
    if (as == kNoObject) return;
    auto deep = [&](int i, int j) { const size_t c = lava.cell(i, j); return crater_[c] ? 0.0f : rock[c] + lava.deep[c]; };
    auto point = [&](int i, int j) { const glm::vec2 m = lava.middle(i, j); const float d = deep(i, j); return glm::vec3(m.x, slope.bed[lava.cell(i, j)] + (d > 0.09f ? d : -0.5f), m.y); };
    for (int z = 0; z * kPieces < lava.h; ++z) for (int x = 0; x * kPieces < lava.w; ++x) {
        std::vector<glm::vec3> out;
        for (int j = z * kPieces; j < std::min((z + 1) * kPieces, lava.h - 1); ++j) for (int i = x * kPieces; i < std::min((x + 1) * kPieces, lava.w - 1); ++i) {
            if (std::max({deep(i, j), deep(i + 1, j), deep(i, j + 1), deep(i + 1, j + 1)}) < 0.09f) continue;
            const glm::vec3 a = point(i, j), b = point(i + 1, j), c = point(i, j + 1), d = point(i + 1, j + 1);
            for (glm::vec3 p : {a, c, b, b, c, d}) out.push_back(p);
        }
        if (!out.empty()) physics_.patch(kPatch + z * 1000 + x, out, as);
    }
}

std::optional<glm::vec3> Slides::glowing(glm::vec3 at) const {
    float best = 1e9f;
    std::optional<glm::vec3> to;
    for (int j = 0; j < lava.h; ++j) for (int i = 0; i < lava.w; ++i) {
        const size_t c = lava.cell(i, j);
        if (lava.deep[c] < 0.2f || heat[c] < 0.4f) continue;
        const glm::vec2 m = lava.middle(i, j), d = m - glm::vec2(at.x, at.z);
        if (glm::dot(d, d) < best) { best = glm::dot(d, d); to = glm::vec3(m.x, lava.bed[c] + lava.deep[c], m.y); }
    }
    return to;
}
} // namespace fr
