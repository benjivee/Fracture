#include "game/slides.h"
#include "game/water.h"
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep;
constexpr int kDamRow = static_cast<int>((land::kDam - land::kCanyonLo.y) / land::kSquare);        // the row of squares it stands in
constexpr int kPlenty = 2200;                                // with so much falling already, no more is torn down
const glm::vec2 kSnowFrom(660, 746);                         // x: where the loose snow lies
}

Slides::Slides(Physics& p, Destruction& d)
    : lake(land::kCanyonLo, land::kSquare, land::kWater.x, land::kWater.y, {}),
      snow(land::kPeakLo, land::kSquare, land::kSnow.x, land::kSnow.y, {.grip = 0.32f, .drag = 0.0012f, .pull = 0.78f, .dense = 380, .fast = 40}), physics_(p), destruction_(d) {
    lake.openEnd = true;
    for (Flow* f : {&lake, &snow}) for (int j = 0; j < f->h; ++j) for (int i = 0; i < f->w; ++i) f->bed[f->cell(i, j)] = land::height(f->middle(i, j));
    for (float& b : lake.bed) b = std::max(b, -1.2f);        // the river is always there: see District::desert()
}

void Slides::reset(int dam) {
    dam_ = dam;
    tick_ = still_ = blow_ = 0;
    broken_ = false;
    drift_ = kNoObject;
    nearLake_.clear();
    nearSnow_.clear();
    std::fill(lake.deep.begin(), lake.deep.end(), 0.0f);
    lake.still();
    for (int j = 0; j < kDamRow; ++j) for (int i = 0; i < lake.w; ++i) { const size_t c = lake.cell(i, j); lake.deep[c] = std::max(0.0f, land::kLake - lake.bed[c]); }
    rock_.clear();
    lookAtDam();
    ++version[0];
    load();
}

// Fresh snow on the upper half of the mountain, ready to go.
void Slides::load() {
    if (drift_ != kNoObject && physics_.get(drift_)) physics_.remove(drift_);
    drift_ = kNoObject;
    snow.still();
    for (int j = 0; j < snow.h; ++j) for (int i = 0; i < snow.w; ++i) {
        const glm::vec2 p = snow.middle(i, j);
        const float edge = std::clamp(std::min(p.x - kSnowFrom.x, kSnowFrom.y - p.x) / 9, 0.0f, 1.0f) * std::clamp((56 - std::abs(p.y - land::kGully)) / 13, 0.0f, 1.0f);
        const size_t c = snow.cell(i, j);
        snow.deep[c] = 3.4f * edge;
        snow.held[c] = 1;
    }
    state = Snow::Waiting;
    settle();
}

// Snow that lies still can be walked on.
void Slides::settle() {
    if (drift_ != kNoObject && physics_.get(drift_)) physics_.remove(drift_);
    drift_ = kNoObject;
    land::Grid& g = land::drift();
    g.lo = snow.lo + 0.5f * snow.step;
    g.step = snow.step;
    g.w = snow.w;
    g.h = snow.h;
    g.y.resize(snow.deep.size());
    for (size_t c = 0; c < snow.deep.size(); ++c) g.y[c] = snow.deep[c] > 0.12f ? snow.bed[c] + snow.deep[c] : snow.bed[c] - 0.4f;
    g.skip.assign(static_cast<size_t>((g.w - 1) * (g.h - 1)), 0);
    bool any = false;
    for (int j = 0; j + 1 < g.h; ++j) for (int i = 0; i + 1 < g.w; ++i) {
        const size_t c = snow.cell(i, j), w = static_cast<size_t>(g.w);
        const bool snowy = std::max({snow.deep[c], snow.deep[c + 1], snow.deep[c + w], snow.deep[c + w + 1]}) > 0.12f;
        g.skip[static_cast<size_t>(j * (g.w - 1) + i)] = !snowy;
        any |= snowy;
    }
    if (any) {
        ObjectDesc o;
        o.name = "Snow";
        o.shape = ShapeKind::Land;
        o.cell = land::Drift;
        o.mat = MaterialId::Stone;
        o.surface = static_cast<int>(Surface::Snow);
        o.dynamic = false;
        drift_ = physics_.add(o);
    }
    ++version[1];
}

// How high the water can rise in front of each column of the dam before it runs over or through it.
void Slides::lookAtDam() {
    constexpr float slot = 0.8f;
    constexpr int kSlots = static_cast<int>(kRim / slot + 0.5f);
    std::vector<uint32_t> full(static_cast<size_t>(lake.w), 0);
    const auto& spots = physics_.spots();
    const auto& objects = physics_.objects();
    for (ObjectId i = 0; i < objects.size(); ++i) {
        if (std::abs(spots[i].pos.z - land::kDam) > 3.6f || std::abs(spots[i].pos.x - land::kRiver) > 34 || !objects[i].alive || !destruction_.isStanding(i) || destruction_.siteOf(i) != dam_) continue;
        const Object& o = objects[i];
        const glm::vec3 h = o.desc.shape == ShapeKind::Cell ? glm::vec3(spots[i].across * 0.5f) : o.desc.size * 0.5f, p = o.curr.pos;
        if (p.y < 0) continue;
        for (int c = 0; c < lake.w; ++c) {
            const float x = lake.lo.x + lake.step * (static_cast<float>(c) + 0.5f);
            if (std::abs(x - p.x) > h.x - 0.2f) continue;
            for (int s = 0; s < kSlots; ++s) if (const float y = (static_cast<float>(s) + 0.5f) * slot; std::abs(y - p.y) < h.y) full[static_cast<size_t>(c)] |= 1u << s;
        }
    }
    if (rock_.empty()) for (uint32_t f : full) rock_.push_back(~f);
    for (size_t c = 0; c < full.size(); ++c) full[c] |= rock_[c];
    bool open = false;
    for (int c = 0; c < lake.w; ++c) {
        const size_t q = lake.cell(c, kDamRow);
        const float ground = std::max(-1.2f, land::height(lake.middle(c, kDamRow)));
        float sill = ground;
        while (sill < kRim - 0.01f && (full[static_cast<size_t>(c)] >> static_cast<int>((sill + 0.05f) / slot) & 1u)) sill = (std::floor((sill + 0.05f) / slot) + 1) * slot;
        if (ground > kRim) sill = ground;
        lake.bed[q] = sill;
        if (sill < kRim - 0.4f) { open = true; lake.deep[q] = std::max(0.0f, lake.deep[q]); }
        else if (!broken_) lake.deep[q] = 0;
        const size_t up = lake.cell(c, kDamRow - 1);
        if (sill < kRim - 0.4f && lake.bed[up] + lake.deep[up] > sill + 0.15f) lake.awake = true;
    }
    if (open && !broken_ && lake.awake) { broken_ = true; still_ = 0; news_ = "The dam is breaking! The water is coming down the canyon"; }
    if (!open && broken_) { broken_ = false; news_ = "The dam is whole again. The lake fills up"; }
}

std::string Slides::flood() {
    const float level = lake.top({land::kRiver, -230});
    if (level < 12 || broken_) {
        destruction_.rebuild(dam_);
        for (int j = 0; j < kDamRow; ++j) for (int i = 0; i < lake.w; ++i) { const size_t c = lake.cell(i, j); lake.deep[c] = std::max(0.0f, land::kLake - lake.bed[c]); }
        for (size_t c = lake.cell(0, kDamRow); c < lake.deep.size(); ++c) lake.deep[c] = 0;
        lake.still();
        broken_ = false;
        ++version[0];
        blow_ = 45;
        return "The dam is mended, the lake is full, and here it goes again";
    }
    blow_ = 1;
    return "The dam of Red Canyon is breaking!";
}

std::string Slides::avalanche() {
    const bool again = state != Snow::Waiting;
    if (state == Snow::Moving) return "The snow is coming down already";
    if (again) load();
    start_ = {715, land::kGully};
    state = Snow::Moving;
    crack_ = 4;
    still_ = 0;
    return "Avalanche on Frost Peak!";
}

void Slides::bang(glm::vec3 at, float kilograms) {
    if (state != Snow::Waiting) return;
    const glm::vec2 p(at.x, at.z), near(std::clamp(at.x, kSnowFrom.x, kSnowFrom.y), std::clamp(at.z, land::kGully - 50, land::kGully + 50));
    if (glm::distance(p, near) > 8 + 22 * std::cbrt(kilograms) || std::abs(at.y - land::height(near)) > 30 + 20 * std::cbrt(kilograms)) return;
    news_ = avalanche();
    start_ = near;
}

float Slides::shaking(glm::vec3 at) const {
    float s = 0;
    for (const Flow* f : {&lake, &snow}) if (f->awake && f->speed > 4) if (const auto m = loudest(*f)) s = std::max(s, std::clamp(1.1f - glm::distance(at, *m) / 130, 0.0f, 1.0f) * std::min(0.45f, f->speed * 0.02f));
    return s;
}

std::optional<glm::vec3> Slides::loudest(const Flow& f) const {
    glm::dvec3 sum(0);
    double all = 0;
    const size_t first = &f == &lake ? f.cell(0, kDamRow) : 0;
    for (size_t c = first; c < f.deep.size(); c += 5) {
        if (f.deep[c] < 0.3f) continue;
        const glm::vec2 v = f.velocity(c);
        const double w = std::min(f.deep[c], 4.0f) * glm::dot(v, v);
        const glm::vec2 m = f.middle(static_cast<int>(c % static_cast<size_t>(f.w)), static_cast<int>(c / static_cast<size_t>(f.w)));
        sum += glm::dvec3(m.x, f.bed[c] + f.deep[c], m.y) * w;
        all += w;
    }
    if (all < 40) return std::nullopt;
    return glm::vec3(sum / all);
}

// What stands in the way is pushed, and torn off when it cannot hold.
void Slides::press(Flow& f, std::vector<ObjectId>& near) {
    const auto& objects = physics_.objects();
    if (tick_ % 15 == 0 || near.empty()) {
        near.clear();
        std::fill(f.rough.begin(), f.rough.end(), 0.0f);
        const auto& spots = physics_.spots();
        for (ObjectId i = 0; i < spots.size(); ++i) {
            if (!objects[i].alive || (!objects[i].desc.structural && !objects[i].desc.dynamic)) continue;
            const auto c = f.find({spots[i].pos.x, spots[i].pos.z});
            if (!c || f.deep[*c] < 0.2f) continue;
            const float low = spots[i].pos.y - spots[i].reach * 0.5f;
            if (low > f.bed[*c] + f.deep[*c] + 0.4f) continue;
            if (objects[i].desc.structural && destruction_.siteOf(i) != dam_) f.rough[*c] = std::min(0.05f, f.rough[*c] + 0.0012f * std::min(4.0f, spots[i].across * spots[i].reach));
            near.push_back(i);
        }
    }
    if (near.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    for (int n = 0; n < 40; ++n) {                           // loose things wake up when it reaches them
        const Object* o = physics_.get(near[rng_() % near.size()]);
        if (o && o->desc.dynamic && !bi.IsActive(o->body) && Water::carries(f, *o, glm::length(f.velocity(glm::vec2(o->curr.pos.x, o->curr.pos.z))))) bi.ActivateBody(o->body);
    }
    if (physics_.movingCount() > kPlenty) return;
    const bool snowy = &f == &snow;
    for (int n = 0; n < (snowy ? 16 : 9); ++n) {
        const ObjectId i = near[rng_() % near.size()];
        const Object* o = physics_.get(i);
        if (!o || !destruction_.isStanding(i)) continue;
        const glm::vec3 at = o->curr.pos, s = o->desc.size;
        const auto c = f.find({at.x, at.z});
        if (!c) continue;
        const float top = f.bed[*c] + f.deep[*c];
        if (at.y - 0.3f * s.y > top) continue;
        const glm::vec2 v = f.velocity(*c);
        const float speed = glm::length(v);
        if (speed < 1.6f) continue;
        const glm::vec3 dir(v.x / speed, 0, v.y / speed);
        const bool dam = destruction_.siteOf(i) == dam_ && dam_ >= 0;
        const float face = std::max(s.x, s.z) * std::min(s.y, 3.0f), thrust = (0.5f * speed * speed + 4.9f * std::min(f.deep[*c], 6.0f)) * f.style.dense * 1.5f;     // pascals
        if (o->desc.mat == MaterialId::Glass) destruction_.hit(i, at, dir, 60 * speed, 4);
        else if (dam) { if (speed > 3 && random() < 0.35f) destruction_.hit(i, at + glm::vec3(0, 0, -2), glm::vec3(0, 0, 1), 9.0e5f, 3); }          // the hole widens
        else if (!destruction_.pull(i, dir, thrust * face) && o->desc.mat != MaterialId::Steel && random() < 0.3f) destruction_.hit(i, at, dir, (snowy ? 26.0f : 38.0f) * speed * speed * std::min(4.0f, face), 3);
    }
}

void Slides::step() {
    ++tick_;
    if (blow_ > 0 && --blow_ == 0) {                         // charges at the foot and halfway up of the dam
        for (float x : {-9.0f, 0.0f, 9.0f}) destruction_.explode({land::kRiver + x, 4.2f, land::kDam + 3.4f}, 15);
        for (float x : {-3.0f, 3.0f}) destruction_.explode({land::kRiver + x, 12, land::kDam + 2.6f}, 13);
    }
    if (tick_ % 20 == 0 && dam_ >= 0) lookAtDam();
    // The water. Twice the time in every other step is accurate enough.
    if (lake.awake && tick_ % 2 == 0) {
        lake.run(2 * dt, 9.81f);
        double wet = 0;
        const float sinks = (broken_ ? 0.006f : 0.05f) * 2 * dt;                               // the ground takes some of it
        for (size_t c = lake.cell(0, kDamRow + 1); c < lake.deep.size(); ++c) if (lake.deep[c] > 0) { lake.deep[c] = std::max(0.0f, lake.deep[c] - sinks); wet += lake.deep[c]; }
        ++version[0];
        still_ = lake.speed < 0.25f && wet < 60 ? still_ + 1 : 0;
        if (still_ > 60) { still_ = 0; if (!broken_) lake.still(); else if (lake.speed < 0.05f) lake.awake = false; }
    }
    if (lake.awake) press(lake, nearLake_); else nearLake_.clear();
    if (!broken_ && tick_ % 6 == 0) {                        // a whole dam: the lake fills up again
        const float level = lake.top({land::kRiver, -230});
        if (level < land::kLake - 0.05f) {
            const float to = std::min(land::kLake, level + 0.09f);
            for (int j = 0; j < kDamRow; ++j) for (int i = 0; i < lake.w; ++i) { const size_t c = lake.cell(i, j); if (lake.bed[c] < to) lake.deep[c] = std::max(lake.deep[c], to - lake.bed[c]); }
            ++version[0];
        }
    }
    // The snow. A crack runs through it, and what is loose goes.
    if (state != Snow::Moving) return;
    if (drift_ != kNoObject) { physics_.remove(drift_); drift_ = kNoObject; }
    snow.awake = true;
    if (crack_ < 200) {
        crack_ += 42 * dt;
        for (int j = 0; j < snow.h; ++j) for (int i = 0; i < snow.w; ++i) if (glm::distance(snow.middle(i, j), start_) < crack_) snow.held[snow.cell(i, j)] = 0;
    }
    if (tick_ % 2 == 0) { snow.run(2 * dt, 9.81f); ++version[1]; }
    press(snow, nearSnow_);
    // What barely creeps any more is at rest.
    const std::optional<glm::vec3> loud = tick_ % 20 == 0 ? loudest(snow) : glm::vec3(0);
    if (crack_ > 120 && tick_ % 20 == 0) still_ = !loud || snow.speed < 1.0f ? still_ + 1 : 0;
    if (crack_ > 120 && still_ > 5) {
        snow.still();
        state = Snow::Lying;
        still_ = 0;
        nearSnow_.clear();
        settle();
        news_ = "The snow has come to rest";
    }
}
} // namespace fr
