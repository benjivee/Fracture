// The lake, the flood, the wave and the lava as the player meets them: the surface, the spray, and how they shake and sound. What they do is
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
            // And those from before 0.35.1 a smaller bay, 206 by 123 squares from (-84, -92).
            constexpr int bayWide = 206, bayHigh = 123;
            const bool old = a && b && a->size() == b->size() && a->size() == (which ? static_cast<size_t>(bayWide * bayHigh) : oldSize);
            const glm::ivec2 shift = glm::ivec2((glm::vec2(-84, -92) - f.lo) / f.step);
            auto kept = [&](const std::vector<uint8_t>& s, size_t c) {
                if (!old) return s[c];
                if (which) {
                    const int i = static_cast<int>(c) % f.w - shift.x, j = static_cast<int>(c) / f.w - shift.y;
                    return i >= 0 && j >= 0 && i < bayWide && j < bayHigh ? s[static_cast<size_t>(j * bayWide + i)] : uint8_t{0};
                }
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
                if (which) return kept(*a, c) > 1 ? froth(f, c, 4.5f + 40 * slope) : 0.0f;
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
    layLava();
}

// The lava, hot and cold. It lies on the ground as it was before the first eruption.
void App::layLava() {
    const Flow& f = slides_->slope;
    const size_t n = f.bed.size();
    std::shared_ptr<const std::vector<uint8_t>> a, b;
    float part = 0;
    if (show_) {
        const auto& ticks = show_->clip().ticks;
        const int last = static_cast<int>(ticks.size()) - 1, now = std::min(static_cast<int>(show_->at()), last);
        a = b = ticks[static_cast<size_t>(now)]->sheets[2];
        for (int to = now + 1; to <= std::min(last, now + 4); ++to) if (ticks[static_cast<size_t>(to)]->sheets[2] != a) { b = ticks[static_cast<size_t>(to)]->sheets[2]; part = (show_->at() - static_cast<float>(now)) / static_cast<float>(to - now); break; }
        if (!a || a->size() != 2 * n + 1 || !b || b->size() != a->size()) { a = b = nullptr; part = 0; }      // recorded before there was a volcano
        if (laidLava_ == -2 && lavaFrom_ == a.get() && (a == b || !a)) return;
        laidLava_ = -2;
        lavaFrom_ = a.get();
    } else if (laidLava_ == slides_->lavaVersion) return;
    else laidLava_ = slides_->lavaVersion;
    std::vector<uint8_t> wet;
    if (show_) {
        const std::vector<uint8_t>&from = a ? *a : slides_->asleep, &to = b ? *b : slides_->asleep;
        auto mixed = [&](size_t c) { return glm::mix(static_cast<float>(from[c]), static_cast<float>(to[c]), std::clamp(part, 0.0f, 1.0f)); };
        eruptAge_ = from.back() ? 0.5f * (mixed(2 * n) - 1) : -1;
        const auto points = surfaceOf(f, wet, [&](size_t c) { return 0.1f * mixed(c); }, [&](size_t c, float) { return 0.95f / 255 * mixed(n + c); });
        renderer_->sheet(2, points, wet);
    } else {
        const auto points = surfaceOf(f, wet, [&](size_t c) { return slides_->rock[c] + slides_->lava.deep[c]; }, [&](size_t c, float) { return 0.95f * slides_->heat[c]; });
        renderer_->sheet(2, points, wet);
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
    DrawItem d;                                              // the lava, which nothing shines through
    d.cell = sheetCell(2);
    d.pos = middleOf(slides_->slope);
    d.size = boxOf(slides_->slope);
    d.surface = static_cast<int>(Surface::Flood);
    d.tint = {0.10f, 0.95f, 0.10f};                          // green: it is lava, see forward.frag
    out.push_back(d);
}

// What stands over the crater: a little steam at all times, and in an eruption a column of ash. All of it follows from the time, for the replays.
void App::drawPlume(std::vector<DrawItem>& out, std::vector<Dust>& dust, float age, float time) const {
    const glm::vec3 from(land::kCrater.x, land::kPit + 3, land::kCrater.y);
    auto fr = [](float v) { return v - std::floor(v); };
    for (int i = 0; i < 16; ++i) {
        const float k = static_cast<float>(i), h = fr(k / 16 + time * 0.03f), a = k * 2.4f;
        dust.push_back({from + glm::vec3(std::cos(a) * 7 + 26 * h * h, 4 + 46 * h, std::sin(a) * 7 + 8 * h * h), 9 + 16 * h, {0.62f, 0.60f, 0.58f, 0.26f * std::min(1.0f, h * 6) * (1 - h)}, a + h});
    }
    const float since = age - Slides::kBlast;
    if (age < 0 || since < 0) return;
    const float grown = 1 - std::exp(-since / 9), strong = glm::smoothstep(Slides::kCold, Slides::kPours + 4, age), tall = 40 + 230 * grown;
    if (strong <= 0) return;
    for (int i = 0; i < 230; ++i) {                          // it rises, widens and drifts away with the wind
        const float k = static_cast<float>(i), h = fr(k * 0.618034f + time * 0.045f), y = h * tall, a = k * 2.399963f + time * 0.12f;
        const float r = (8 + 30 * h + 22 * h * h) * std::sqrt(fr(k * 0.7549f)), heat = std::exp(-h * 34) * strong;
        const glm::vec3 ash = glm::vec3(0.15f, 0.135f, 0.13f) * (0.75f + 0.9f * h + 0.5f * fr(k * 0.43f));
        dust.push_back({from + glm::vec3(std::cos(a) * r + 70 * h * h, y, std::sin(a) * r + 22 * h * h), 15 + 50 * h, {glm::mix(ash, glm::vec3(1.5f, 0.38f, 0.06f), heat), 0.80f * strong * std::min({1.0f, h * 14, (1 - h) * 3.5f}) * std::min(1.0f, since)}, a});
    }
    for (int i = 0; i < 90; ++i) if (age < Slides::kPours + 2) {      // the fountain: drops of lava that go up and come down again
        const float k = static_cast<float>(i), t = fr(k * 0.618034f + time * 0.31f) * 3.2f, up = 15 + 11 * fr(k * 0.37f), a = k * 2.399963f, y = up * t - 4.9f * t * t;
        if (t > since || y < -4) continue;
        DrawItem d;
        d.mesh = MeshId::Rock;
        d.pos = from + glm::vec3(std::cos(a) * t * 3.6f * fr(k * 0.71f), y, std::sin(a) * t * 3.6f * fr(k * 0.71f));
        d.rot = glm::angleAxis(a + t * 4, glm::normalize(glm::vec3(0.4f, 1, 0.2f)));
        d.size = glm::vec3(0.5f + 1.1f * fr(k * 0.53f));
        d.surface = static_cast<int>(Surface::Stone);
        d.tint = {1.6f, 0.50f, 0.12f};
        d.glow = 14 - 3 * t;
        out.push_back(d);
    }
}

void App::showSlides(float dt) {
    if (dt <= 0) return;
    static uint32_t seed = 5;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    if (const float s = slides_->shaking(player_->feet(1)); s > 0) shake_ = std::max(shake_, s);
    if (std::string s = slides_->takeNews(); !s.empty()) { say(std::move(s)); recount_ = 0; }
    // Flames and smoke where the lava comes to something new, and over it.
    if (slides_->erupting()) for (float n = 60 * dt; n > random(0, 1); --n) {
        const Flow& f = slides_->lava;
        const glm::vec3 me = player_->feet(1);
        size_t c = 0;
        bool ok = false;
        for (int tries = 0; tries < 12 && !ok; ++tries) {
            const float a = random(0, 6.283f), r = 90 * std::sqrt(random(0, 1));
            if (const auto at = f.find({me.x + std::cos(a) * r, me.z + std::sin(a) * r})) { c = *at; ok = f.deep[c] > 0.15f && slides_->heat[c] > 0.3f; }
        }
        if (!ok) continue;
        const glm::vec2 m = f.middle(static_cast<int>(c % static_cast<size_t>(f.w)), static_cast<int>(c / static_cast<size_t>(f.w)));
        const glm::vec3 at(m.x + random(-1.5f, 1.5f), f.bed[c] + f.deep[c] + 0.1f, m.y + random(-1.5f, 1.5f));
        if (random(0, 1) < 0.45f) effects_.flame(at, {0, 0.5f, 0}, random(0.4f, 1.1f) * slides_->heat[c]);
        else effects_.smoke(at, {random(-0.4f, 0.8f), random(1, 2.5f), random(-0.4f, 0.4f)}, random(1, 2.6f), {0.13f, 0.12f, 0.12f, 0.30f}, random(1.5f, 3));
    }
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

// What the lava does to the player: nobody can stand on it.
void App::feelLava() {
    player_->toss = glm::vec3(0);
    const bool now = slides_->erupting();
    glm::vec3 at = player_->feet(1);
    if (wasErupting_ && !now) if (const float d = slides_->rockAt({at.x, at.z}); d > 0.1f && at.y < land::height({at.x, at.z}) + d) { if (garage_->driven()) getOut(); at.y = land::height({at.x, at.z}) + d + 0.1f; player_->teleport(at, player_->yaw(), player_->pitch()); }
    wasErupting_ = now;
    if (const auto* car = garage_->driven()) {
        const Object* o = physics_->get(car->frame);
        if (!o || slides_->hot(o->curr.pos - glm::vec3(0, 0.5f * o->desc.size.y, 0)) < 0.3f) return;
        fire_->heatAround(o->curr.pos, 3, 0.4f);
        if ((heatIn_ += Physics::kStep) < 1.2f) return;
        getOut();
        say("The lava got your ride!");
        at = player_->feet(1);
    }
    heatIn_ = 0;
    if (const float hot = slides_->hot(at); hot > 0) {
        const glm::vec3 way = slides_->wayOut(at) * (3 + 5 * hot);
        player_->toss = {way.x, 3.5f + 3 * hot, way.z};
        if (hot > 0.3f) { shake_ = std::max(shake_, 0.25f); if (messageTime_ <= 0.5f) say("Hot! Get off the lava"); }
    }
}

void App::hearSlides() {
    const glm::vec3 me = player_->eye(1);
    // The mountain. Up close even the lake in its crater can be heard.
    const glm::vec3 crater(land::kCrater.x, land::kTop, land::kCrater.y);
    if (const float t = slides_->eruptAge(); t >= 0) {
        const float loud = t < Slides::kBlast ? 0.3f + 0.1f * t : 1 - 0.85f * glm::smoothstep(Slides::kPours - 4, Slides::kPours + 8, t);
        if (t < Slides::kPours + 8) { sound_.hum(Loop::Rumble, crater, loud, 0.5f, 260); if (t > Slides::kBlast) sound_.hum(Loop::Booster, crater, loud * 0.7f, 0.35f, 200); }
        if (heardErupt_ < Slides::kBlast && t >= Slides::kBlast) { sound_.play(Snd::Blast, crater, 1.5f, 0.45f, 300); sound_.play(Snd::Thunder, crater, 1.2f, 0.5f, 300); }
        heardErupt_ = t;
    } else heardErupt_ = -1;
    if (glm::distance(glm::vec2(me.x, me.z), land::kCrater) < 420) if (const auto at = slides_->glowing(me)) sound_.hum(Loop::Fire, *at, slides_->erupting() ? 0.9f : 0.6f, 0.6f, 30);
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
