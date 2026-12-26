// The tsunami: a wave that comes in from the open sea over the beach, Harbor Bay and East City. It is the same kind of water as the flood in
// the canyon (flow.h). Only at the southern edge, far out, is it told how high to stand.
#include "game/slides.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep;
constexpr float kBed = -9, kQuay = 164, kEastSea = 154, kHarbourWest = 96, kHarbourEast = 342;      // see District::harbour() and eastCity()
bool in(glm::vec2 p, float x0, float x1, float z0, float z1) { return p.x > x0 && p.x < x1 && p.y > z0 && p.y < z1; }
}

void Slides::shore() {
    open_.assign(bay.bed.size(), 0);
    for (int j = 0; j < bay.h; ++j) for (int i = 0; i < bay.w; ++i) {
        const glm::vec2 p = bay.middle(i, j);
        const size_t c = bay.cell(i, j);
        float bed = land::height(p);                         // 0 in the city, and hills and the beach in the west
        if (p.x > kHarbourWest) bed = p.y > (p.x < kHarbourEast ? kQuay : kEastSea) ? kBed : 0.0f;
        else if (p.y > land::kCoastHi.y) bed = kBed;
        open_[c] = bed < kSea;
        // What stands in the water: the breakwaters, the mole, and the wall along East City.
        const float half = bay.step * 0.5f;
        if (std::abs(p.y - 291) < half && p.x < kHarbourEast) bed = 1.8f;
        if (std::abs(p.x - kHarbourWest - 1.5f) < half && (in(p, 0, 999, 165, 232) || in(p, 0, 999, 256, 291))) bed = 1.8f;
        if (in(p, 332, 342, 164, 266)) bed = 0.4f;
        if (in(p, 339, 343, 266, 291)) bed = 1.8f;
        if (p.x < land::kCoastLo.x + 4 && p.y > 153 && p.y < 291) bed = 3;
        if (std::abs(p.y - kEastSea) < half && p.x > kHarbourEast) bed = 2;
        bay.bed[c] = bed;
    }
}

std::string Slides::surge() {
    if (surging()) return "The wave is already here";
    for (size_t c = 0; c < bay.deep.size(); ++c) bay.deep[c] = open_[c] ? std::max(0.0f, kSea - bay.bed[c]) : 0.0f;
    bay.still();
    bay.awake = true;
    age_ = 0;
    ++bayVersion;
    return "Tsunami! The sea draws back at Harbor Bay and East City. Get up high";
}

void Slides::calm() { if (age_ >= 0) age_ = std::max(age_, kOver - 14); }

void Slides::sea() {
    age_ += dt;
    if (tick_ % 2 == 0) {
        const float g = 9.81f, before = age_ < kComes ? -2.2f * glm::smoothstep(0.0f, 3.0f, age_) : 0.0f;
        const float wave = kHigh * glm::smoothstep(kComes, kComes + 1.5f, age_) * (1 - glm::smoothstep(kGone, kGone + 9, age_)) + before * (1 - glm::smoothstep(kComes, kComes + 1.5f, age_));
        for (int i = 0; i < bay.w; ++i) {
            // It is lower towards both ends, so that it has no edges.
            const float x = bay.middle(i, 0).x, share = glm::smoothstep(land::kBayLo.x - 20, 60.0f, x) * (1 - 0.6f * glm::smoothstep(690.0f, 740.0f, x)), high = wave * share;
            const float still = kSea - kBed, now = std::max(0.5f, still + high), speed = 2 * (std::sqrt(g * still) - std::sqrt(g * now));
            for (int j : {bay.h - 1, bay.h - 2}) { bay.deep[bay.cell(i, j)] = now; if (age_ < kGone + 9) bay.drive(i, j, speed); }
        }
        bay.run(2 * dt, g);
        // Drains, cellars and the ground take what stays behind on land. Out at sea everything finds its old level again.
        const float sinks = glm::mix(0.02f, 0.30f, glm::smoothstep(50.0f, kOver - 10, age_)) * 2 * dt, settles = 1.2f * glm::smoothstep(50.0f, kOver, age_) * 2 * dt;
        for (int j = 0; j < bay.h; ++j) for (int i = 0; i < bay.w; ++i) {
            const size_t c = bay.cell(i, j);
            float& d = bay.deep[c];
            // The sea draws back first, all along the shore, until the wave is there.
            if (open_[c] && age_ < 12 && d > 4 && bay.bed[c] + d < kSea + 0.4f) d -= 0.45f * 2 * dt * (1 - glm::smoothstep(230.0f, 330.0f, bay.middle(i, j).y));
            if (open_[c]) d += (std::max(0.0f, kSea - bay.bed[c]) - d) * std::min(1.0f, settles);
            else if (d > 0) d = std::max(0.0f, d * (1 - 1.1f * 2 * dt * (1 - glm::smoothstep(land::kBayLo.y, land::kBayLo.y + 70, bay.middle(i, j).y))) - sinks);      // far inland it ends
        }
        ++bayVersion;
    }
    press(bay, nearBay_);
    if (age_ > kOver) {
        age_ = -1;
        nearBay_.clear();
        std::fill(bay.deep.begin(), bay.deep.end(), 0.0f);
        bay.still();
        ++bayVersion;
    }
}

std::optional<glm::vec3> Slides::roaring(glm::vec3 at) const {
    float best = 1e9f;
    std::optional<glm::vec3> to;
    for (int j = 0; j < bay.h; j += 2) for (int i = 0; i < bay.w; i += 2) {
        const size_t c = bay.cell(i, j);
        if (bay.deep[c] < 0.4f) continue;
        const glm::vec2 m = bay.middle(i, j), v = bay.velocity(c), d = m - glm::vec2(at.x, at.z);
        if (glm::dot(v, v) < 9 || glm::dot(d, d) > best) continue;
        best = glm::dot(d, d);
        to = glm::vec3(m.x, bay.bed[c] + bay.deep[c], m.y);
    }
    return to;
}
} // namespace fr
