// The lake, the flood and the avalanche as the player meets them: their surfaces, their spray, and how they shake and sound. What they do is
// in slides.cpp.
#include "game/app.h"
#include "render/cells.h"
#include <cmath>

namespace fr {
namespace {
glm::vec3 boxOf(const Flow& f) { return {f.step * static_cast<float>(f.w), 120, f.step * static_cast<float>(f.h)}; }
glm::vec3 middleOf(const Flow& f) { return {f.lo.x + f.step * static_cast<float>(f.w) * 0.5f, 40, f.lo.y + f.step * static_cast<float>(f.h) * 0.5f}; }

// One point for the middle of every square. Where it is dry the sheet dives under the ground, so that its edge is where the two meet.
template <class Deep, class Speed> std::vector<Vertex> surfaceOf(const Flow& f, bool snow, std::vector<uint8_t>& wet, Deep deep, Speed speed) {
    const size_t n = f.bed.size(), w = static_cast<size_t>(f.w);
    std::vector<float> top(n);
    wet.assign(n, 0);
    const float thin = snow ? 0.25f : 0.09f;                 // a thinner layer would lie level with the roads and flicker through them
    for (size_t c = 0; c < n; ++c) {
        const float d = deep(c);
        if (d > thin || (!snow && f.bed[c] < -1.1f)) { wet[c] = 1; top[c] = f.bed[c] + d; continue; }
        float near = f.bed[c] - 7;                           // well under the hill, whose own triangles are larger than these squares
        bool shore = false;
        for (int k = 0; k < 4; ++k) {
            const int i = static_cast<int>(c % w) + (k == 0) - (k == 1), j = static_cast<int>(c / w) + (k == 2) - (k == 3);
            if (i < 0 || j < 0 || i >= f.w || j >= f.h) continue;
            const size_t o = f.cell(i, j);
            if (const float e = deep(o); e > thin || (!snow && f.bed[o] < -1.1f)) { near = shore ? std::min(near, f.bed[o] + e) : f.bed[o] + e; shore = true; }
        }
        top[c] = shore ? std::min(f.bed[c] - 0.5f, near) : near;
    }
    const glm::vec3 size = boxOf(f), mid = middleOf(f);
    std::vector<Vertex> out(n);
    for (int j = 0; j < f.h; ++j) for (int i = 0; i < f.w; ++i) {
        const size_t c = f.cell(i, j), l = i ? c - 1 : c, r = i + 1 < f.w ? c + 1 : c, u = j ? c - w : c, d = j + 1 < f.h ? c + w : c;
        const glm::vec2 m = f.middle(i, j);
        glm::vec2 lean((top[l] - top[r]) / (2 * f.step), (top[u] - top[d]) / (2 * f.step));
        if (!snow) lean = glm::clamp(lean, -0.35f, 0.35f);
        const float white = snow ? 0 : speed(c, glm::length(glm::vec2(top[r] - top[l], top[d] - top[u])) / (2 * f.step));
        out[c] = {(glm::vec3(m.x, top[c], m.y) - mid) / size, glm::normalize(glm::vec3(lean.x, 1, lean.y)) * size * (1 + white)};
    }
    return out;
}
// Behind the dam the water is clear, below it it carries the desert along.
float mud(const Flow& f, size_t c) { return f.lo.y + f.step * static_cast<float>(c / static_cast<size_t>(f.w)) > land::kDam ? 0.22f : 0.0f; }
}

// Hands the two surfaces to the graphics chip, when they changed.
void App::layWater() {
    std::vector<uint8_t> wet;
    if (show_) {
        // The recording has them every few moments. Between two of them they are blended.
        const auto& ticks = show_->clip().ticks;
        const int now = std::min(static_cast<int>(show_->at()), static_cast<int>(ticks.size()) - 1);
        for (int k = 0; k < 2; ++k) {
            const Flow& f = k ? slides_->snow : slides_->lake;
            const auto& a = ticks[static_cast<size_t>(now)]->sheets[k];
            int from = now, to = now;
            while (from > 0 && now - from < 5 && ticks[static_cast<size_t>(from - 1)]->sheets[k] == a) --from;
            while (to + 1 < static_cast<int>(ticks.size()) && to - now < 5 && ticks[static_cast<size_t>(to)]->sheets[k] == a) ++to;
            const auto& b = ticks[static_cast<size_t>(to)]->sheets[k];
            const float part = to > from ? std::clamp((show_->at() - static_cast<float>(from)) / static_cast<float>(to - from), 0.0f, 1.0f) : 0;
            const bool ok = a && b && a->size() == f.deep.size() && b->size() == f.deep.size();
            if (laid_[k] == -2 && (!ok || a == b) && laidFrom_[k] == a.get()) continue;
            laid_[k] = -2;
            laidFrom_[k] = a.get();
            auto deep = [&](size_t c) { return ok ? 0.1f * glm::mix(static_cast<float>((*a)[c]), static_cast<float>((*b)[c]), part) : f.deep[c]; };
            const auto points = surfaceOf(f, k, wet, deep, [&](size_t c, float slope) { const float m = mud(f, c); return m > 0 && ok && (*a)[c] > 1 ? m + 0.7f * glm::smoothstep(0.03f, 0.25f, slope) : 0.0f; });
            renderer_->sheet(k, points, wet);
        }
        return;
    }
    for (int k = 0; k < 2; ++k) {
        const Flow& f = k ? slides_->snow : slides_->lake;
        if (laid_[k] == slides_->version[k]) continue;
        laid_[k] = slides_->version[k];
        const auto points = surfaceOf(f, k, wet, [&](size_t c) { return f.deep[c]; }, [&](size_t c, float) { const float m = mud(f, c); return f.deep[c] > 0.1f && m > 0 ? std::min(0.95f, m + 0.07f * glm::length(f.velocity(c))) : 0.0f; });
        renderer_->sheet(k, points, wet);
    }
}

void App::drawWater(std::vector<DrawItem>& out) const {
    for (int k = 0; k < 2; ++k) {
        const Flow& f = k ? slides_->snow : slides_->lake;
        DrawItem d;
        d.cell = sheetCell(k);
        d.pos = middleOf(f);
        d.size = boxOf(f);
        d.surface = static_cast<int>(k ? Surface::Snow : Surface::Flood);
        d.glass = k == 0;
        if (d.glass) d.tint = {0.02f, 0.065f, 0.075f};
        out.push_back(d);
    }
}

void App::showSlides(float dt) {
    if (dt <= 0) return;
    static uint32_t seed = 5;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    if (const float s = slides_->shaking(player_->feet(1)); s > 0) shake_ = std::max(shake_, s);
    if (std::string s = slides_->takeNews(); !s.empty()) { say(std::move(s)); recount_ = 0; }
    for (int k = 0; k < 2; ++k) {                            // spray over fast water, and clouds of powder over the snow
        const Flow& f = k ? slides_->snow : slides_->lake;
        if (!f.awake || f.speed < 3) continue;
        for (float n = (k ? 900.0f : 700.0f) * dt * 1.5f; n > random(0, 1); --n) {
            const size_t c = std::min(static_cast<size_t>(random(0, static_cast<float>(f.deep.size()))), f.deep.size() - 1);
            if (f.deep[c] < 0.25f) continue;
            const glm::vec2 v = f.velocity(c), m = f.middle(static_cast<int>(c % static_cast<size_t>(f.w)), static_cast<int>(c / static_cast<size_t>(f.w)));
            const float fast = glm::length(v);
            if (fast < random(k ? 2.0f : 4.0f, 14)) continue;
            const glm::vec3 at(m.x + random(-1.5f, 1.5f), f.bed[c] + f.deep[c] + 0.4f, m.y + random(-1.5f, 1.5f)), go(v.x * 0.6f, k ? random(1, 4) : random(0.5f, 2.5f), v.y * 0.6f);
            if (k) effects_.smoke(at + glm::vec3(0, 1, 0), go, random(4, 9), {0.92f, 0.95f, 1.0f, 0.46f}, random(2.5f, 5));
            else effects_.smoke(at, go, random(1.2f, 3), {0.86f, 0.80f, 0.72f, 0.40f}, random(0.8f, 1.6f));
        }
    }
}

void App::hearSlides() {
    const glm::vec3 me = player_->eye(1);
    for (int k = 0; k < 2; ++k) {
        const Flow& f = k ? slides_->snow : slides_->lake;
        if (!f.awake || f.speed < 1.5f) continue;
        const auto at = slides_->loudest(f);
        if (!at) continue;
        const float loud = std::min(1.0f, f.speed * 0.07f);
        const glm::vec3 near(at->x, std::min(at->y, me.y + 12), at->z);
        sound_.hum(Loop::Rumble, near, loud, k ? 0.55f : 0.75f, 70);
        sound_.hum(k ? Loop::Wind : Loop::Rain, near, loud * 0.9f, k ? 0.5f : 0.6f, 60);
    }
}
} // namespace fr
