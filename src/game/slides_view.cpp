// The lake and the flood as the player meets them: the surface, the spray, and how they shake and sound. What they do is
// in slides.cpp.
#include "game/app.h"
#include "render/cells.h"
#include <cmath>

namespace fr {
namespace {
glm::vec3 boxOf(const Flow& f) { return {f.step * static_cast<float>(f.w), 120, f.step * static_cast<float>(f.h)}; }
glm::vec3 middleOf(const Flow& f) { return {f.lo.x + f.step * static_cast<float>(f.w) * 0.5f, 40, f.lo.y + f.step * static_cast<float>(f.h) * 0.5f}; }

// One point for the middle of every square. Where it is dry the sheet dives under the ground, so that its edge is where the two meet.
template <class Deep, class Speed> std::vector<Vertex> surfaceOf(const Flow& f, std::vector<uint8_t>& wet, Deep deep, Speed speed) {
    const size_t n = f.bed.size(), w = static_cast<size_t>(f.w);
    std::vector<float> top(n);
    wet.assign(n, 0);
    constexpr float thin = 0.09f;                             // a thinner layer would lie level with the roads and flicker through them
    for (size_t c = 0; c < n; ++c) {
        const float d = deep(c);
        if (d > thin || f.brook[c]) { wet[c] = 1; top[c] = f.bed[c] + d; continue; }
        float near = f.bed[c] - 7;                           // well under the hill, whose own triangles are larger than these squares
        bool shore = false;
        for (int k = 0; k < 4; ++k) {
            const int i = static_cast<int>(c % w) + (k == 0) - (k == 1), j = static_cast<int>(c / w) + (k == 2) - (k == 3);
            if (i < 0 || j < 0 || i >= f.w || j >= f.h) continue;
            const size_t o = f.cell(i, j);
            if (const float e = deep(o); e > thin || f.brook[o]) { near = shore ? std::min(near, f.bed[o] + e) : f.bed[o] + e; shore = true; }
        }
        top[c] = shore ? std::min(f.bed[c] - 0.5f, near) : near;
    }
    const glm::vec3 size = boxOf(f), mid = middleOf(f);
    std::vector<Vertex> out(n);
    for (int j = 0; j < f.h; ++j) for (int i = 0; i < f.w; ++i) {
        const size_t c = f.cell(i, j), l = i ? c - 1 : c, r = i + 1 < f.w ? c + 1 : c, u = j ? c - w : c, d = j + 1 < f.h ? c + w : c;
        const glm::vec2 m = f.middle(i, j);
        glm::vec2 lean((top[l] - top[r]) / (2 * f.step), (top[u] - top[d]) / (2 * f.step));
        lean = glm::clamp(lean, -0.35f, 0.35f);
        const float white = speed(c, glm::length(glm::vec2(top[r] - top[l], top[d] - top[u])) / (2 * f.step));
        out[c] = {(glm::vec3(m.x, top[c], m.y) - mid) / size, glm::normalize(glm::vec3(lean.x, 1, lean.y)) * size * (1 + white)};
    }
    return out;
}
// Behind the dam the water is clear, below it it carries the desert along.
float mud(const Flow& f, size_t c) { return f.lo.y + f.step * static_cast<float>(c / static_cast<size_t>(f.w)) > land::kDam ? 0.22f : 0.0f; }
// Of the wave: how white the water is, by how fast it runs or, in recordings, by how steep it is. It is never quite 0 on land, where it is brown.
float froth(const Flow& f, size_t c, float speed) { return std::min(0.95f, (f.bed[c] > -1 ? 0.10f : 0.0f) + 0.75f * glm::smoothstep(4.5f, 15.0f, speed)); }
// The squares of the bay reach further than the wave is computed well. Towards their edge the drawn surface goes back to the level of the sea.
float meets(const Flow& f, size_t c, float top) {
    const int w = f.w, i = static_cast<int>(c) % w, j = static_cast<int>(c) / w;
    if (f.bed[c] > Slides::kSea) return top;
    return glm::mix(Slides::kSea, top, glm::smoothstep(0.0f, 12.0f, static_cast<float>(std::min({i - 1, w - 2 - i, f.h - 2 - j}))));
}
}

// Hands the surfaces to the graphics chip, when they changed.
void App::layWater() {
    std::vector<uint8_t> wet;
    std::vector<Vertex> points;
    surge_ = show_ ? false : slides_->surging();
    for (int which : {0, 1}) {
        const Flow& f = which ? slides_->bay : slides_->lake;
        const void*& laidFrom = laidFrom_[which];
        int& laid = laid_[which];
        if (show_) {
            // The recording has it every few moments. Between two of them it is blended.
            const auto& ticks = show_->clip().ticks;
            const int now = std::min(static_cast<int>(show_->at()), static_cast<int>(ticks.size()) - 1);
            const auto& a = ticks[static_cast<size_t>(now)]->sheets[which];
            int from = now, to = now;
            while (from > 0 && now - from < 5 && ticks[static_cast<size_t>(from - 1)]->sheets[which] == a) --from;
            while (to + 1 < static_cast<int>(ticks.size()) && to - now < 5 && ticks[static_cast<size_t>(to)]->sheets[which] == a) ++to;
            const auto& next = ticks[static_cast<size_t>(to)]->sheets[which];
            const auto& b = which && !next ? a : next;       // the last moment of a wave
            // Recordings from before 0.31 know only the canyon, 80 by 146 squares.
            constexpr size_t oldWide = 80, oldSize = 80 * 146;
            const bool old = !which && a && b && a->size() == oldSize && b->size() == oldSize;
            auto kept = [&](const std::vector<uint8_t>& s, size_t c) {
                if (!old) return s[c];
                const size_t i = c % static_cast<size_t>(f.w), o = c / static_cast<size_t>(f.w) * oldWide + i;
                return i < oldWide && o < oldSize ? s[o] : uint8_t{0};
            };
            const float part = to > from ? std::clamp((show_->at() - static_cast<float>(from)) / static_cast<float>(to - from), 0.0f, 1.0f) : 0;
            const bool ok = old || (a && b && a->size() == f.deep.size() && b->size() == f.deep.size());
            if (which) { surge_ = ok; if (!ok) { laid = -2; laidFrom = nullptr; continue; } }
            if (laid == -2 && (!ok || a == b) && laidFrom == a.get()) continue;
            laid = -2;
            laidFrom = a.get();
            auto deep = [&](size_t c) {
                const float d = ok ? 0.1f * glm::mix(static_cast<float>(kept(*a, c)), static_cast<float>(kept(*b, c)), part) : f.deep[c];
                return which && d > 0 ? meets(f, c, f.bed[c] + d) - f.bed[c] : d;
            };
            points = surfaceOf(f, wet, deep, [&](size_t c, float slope) {
                if (which) return (*a)[c] > 1 ? froth(f, c, 4.5f + 40 * slope) : 0.0f;
                const float m = mud(f, c);
                return m > 0 && ok && kept(*a, c) > 1 ? m + 0.7f * glm::smoothstep(0.03f, 0.25f, slope) : 0.0f;
            });
        } else {
            const int version = which ? slides_->bayVersion : slides_->version;
            if (laid == version) continue;
            laid = version;
            if (which && !surge_) continue;
            if (which) points = surfaceOf(f, wet, [&](size_t c) { return f.deep[c] > 0 ? meets(f, c, f.bed[c] + f.deep[c]) - f.bed[c] : 0.0f; }, [&](size_t c, float) { return f.deep[c] > 0.1f ? froth(f, c, glm::length(f.velocity(c))) : 0.0f; });
            else points = surfaceOf(f, wet, [&](size_t c) { return f.deep[c]; }, [&](size_t c, float) { const float m = mud(f, c); return f.deep[c] > 0.1f && m > 0 ? std::min(0.95f, m + 0.07f * glm::length(f.velocity(c))) : 0.0f; });
        }
        renderer_->sheet(which, points, wet);
    }
}

void App::drawWater(std::vector<DrawItem>& out) const {
    for (int which : {0, 1}) {
        if (which && !surge_) continue;
        const Flow& f = which ? slides_->bay : slides_->lake;
        DrawItem d;
        d.cell = sheetCell(which);
        d.pos = middleOf(f);
        d.size = boxOf(f);
        d.surface = static_cast<int>(Surface::Flood);
        d.glass = true;
        d.tint = {which ? 1.0f : 0.02f, 0.065f, 0.075f};     // red: it is the wave, see forward.frag
        out.push_back(d);
    }
}

void App::showSlides(float dt) {
    if (dt <= 0) return;
    static uint32_t seed = 5;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    if (const float s = slides_->shaking(player_->feet(1)); s > 0) shake_ = std::max(shake_, s);
    if (std::string s = slides_->takeNews(); !s.empty()) { say(std::move(s)); recount_ = 0; }
    // Spray over fast water.
    for (const Flow* flow : {&slides_->lake, &slides_->bay}) {
        const Flow& f = *flow;
        const bool wave = flow == &slides_->bay;
        if (!f.awake || f.speed < 3) continue;
        for (float n = (wave ? 1900.0f : 700.0f) * dt * 1.5f; n > random(0, 1); --n) {
            const size_t c = std::min(static_cast<size_t>(random(0, static_cast<float>(f.deep.size()))), f.deep.size() - 1);
            if (f.deep[c] < 0.25f) continue;
            const glm::vec2 v = f.velocity(c), m = f.middle(static_cast<int>(c % static_cast<size_t>(f.w)), static_cast<int>(c / static_cast<size_t>(f.w)));
            if (glm::length(v) < random(wave ? 7.0f : 4.0f, wave ? 18.0f : 14.0f)) continue;
            const glm::vec3 at(m.x + random(-1.5f, 1.5f), f.bed[c] + f.deep[c] + 0.4f, m.y + random(-1.5f, 1.5f)), go(v.x * 0.6f, random(0.5f, 2.5f), v.y * 0.6f);
            if (wave) effects_.smoke(at, go, random(1.5f, 4), {0.86f, 0.88f, 0.88f, 0.38f}, random(0.8f, 1.8f));
            else effects_.smoke(at, go, random(1.2f, 3), {0.86f, 0.80f, 0.72f, 0.40f}, random(0.8f, 1.6f));
        }
    }
}

void App::hearSlides() {
    const glm::vec3 me = player_->eye(1);
    if (const Flow& f = slides_->lake; f.awake && f.speed > 1.5f) if (const auto at = slides_->loudest(f)) {
        const float loud = std::min(1.0f, f.speed * 0.07f);
        const glm::vec3 near(at->x, std::min(at->y, me.y + 12), at->z);
        sound_.hum(Loop::Rumble, near, loud, 0.75f, 70);
        sound_.hum(Loop::Rain, near, loud * 0.9f, 0.6f, 60);
    }
    const float age = slides_->surgeAge();
    if (age < 0) return;
    // The sirens of the harbour, until the wave drowns them. Then the wave, from its nearest fast water.
    if (age < 20) sound_.hum(Loop::Siren, {219, 14, 150}, 0.55f * (1 - glm::smoothstep(15.0f, 20.0f, age)), 0.8f, 160);
    if (const auto at = slides_->roaring(me)) {
        const float loud = std::min(1.0f, slides_->bay.speed * 0.07f);
        const glm::vec3 near(at->x, std::min(at->y, me.y + 12), at->z);
        sound_.hum(Loop::Rumble, near, loud, 0.6f, 110);
        sound_.hum(Loop::Rain, near, loud, 0.5f, 90);
        sound_.hum(Loop::Waves, near, loud * 0.8f, 0.8f, 80);
    }
}
} // namespace fr
