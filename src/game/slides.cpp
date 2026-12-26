#include "game/slides.h"
#include "game/water.h"
#include <cmath>

namespace fr {
namespace {
constexpr float dt = Physics::kStep;
constexpr int kDamRow = static_cast<int>((land::kDam - land::kCanyonLo.y) / land::kSquare);        // the row of squares it stands in
constexpr float kBrook = -1.2f;                              // how high the river stands
constexpr int kPlenty = 2200;                                // with so much falling already, no more is torn down
}

Slides::Slides(Physics& p, Destruction& d)
    : lake(land::kCanyonLo, land::kSquare, land::kWater.x, land::kWater.y, {.drag = 0.0011f}), bay(land::kBayLo, land::kBaySquare, land::kBay.x, land::kBay.y, {.drag = 0.0009f}),
      lava(land::kVolcanoLo, land::kSquare, land::kLava.x, land::kLava.y, {.grip = 0.02f, .drag = 0.025f, .dense = 2600, .fast = 9}), slope(land::kVolcanoLo, land::kSquare, land::kLava.x, land::kLava.y, {}), physics_(p), destruction_(d) {
    shore();
    mountain();
    drain_.resize(lake.bed.size());
    for (int j = 0; j < lake.h; ++j) for (int i = 0; i < lake.w; ++i) {
        const size_t c = lake.cell(i, j);
        const glm::vec2 p = lake.middle(i, j);
        const bool canyon = i < land::kCanyonWide;
        float& bed = lake.bed[c];
        bed = land::height(p);
        Drain& d = drain_[c];
        const bool wall = canyon && std::abs(p.y - land::kWallZ) < land::kSquare * 0.5f;
        if (canyon && p.y > land::kCanyonHi.y) bed = -9;     // beyond the wall lies the sea
        if (p.x > land::kCoastHi.x && p.y > 164) bed = -9;   // and beyond the quay of the harbour
        d.sea = bed < kSea && !(canyon && p.y < land::kCanyonHi.y);
        if (canyon && !d.sea) { lake.brook[c] = bed < kBrook; bed = std::max(bed, kBrook); }      // the river is always there: see District::desert()
        if (d.sea) bed = kSea - 0.05f;
        if (wall) {
            bool open = std::abs(p.x - land::kRiver) < land::kMouthHalf;
            for (float a : land::kArches) open |= std::abs(p.x - a) < land::kArchHalf;
            if (!open) bed = std::max(bed, 6.0f);
        }
        if (!canyon && p.x < land::kCoastLo.x + 3 && p.y > 153) bed = 3;                          // the breakwater
        // The further it gets from the canyon, the more of it finds a gully, a cellar or a sand hill to vanish in. So it gets thinner and ends by itself.
        const float away = std::max(0.0f, p.x - land::kCanyonHi.x);
        d.sinks = 0.004f + 0.022f * glm::smoothstep(0.0f, 110.0f, away) + 0.25f * glm::smoothstep(110.0f, 200.0f, away);
    }
}

void Slides::fill() {
    for (int j = 0; j < kDamRow; ++j) for (int i = 0; i < land::kCanyonWide; ++i) { const size_t c = lake.cell(i, j); lake.deep[c] = std::max(0.0f, land::kLake - lake.bed[c]); }
}

void Slides::reset(int dam) {
    dam_ = dam;
    tick_ = still_ = blow_ = 0;
    broken_ = false;
    nearLake_.clear();
    age_ = -1;
    nearBay_.clear();
    std::fill(bay.deep.begin(), bay.deep.end(), 0.0f);
    bay.still();
    ++bayVersion;
    cold();
    std::fill(lake.deep.begin(), lake.deep.end(), 0.0f);
    lake.still();
    fill();
    rock_.clear();
    lookAtDam();
    ++version;
}

// How high the water can rise in front of each column of the dam before it runs over or through it.
void Slides::lookAtDam() {
    constexpr float slot = 0.8f;
    constexpr int kSlots = static_cast<int>(kRim / slot + 0.5f);
    std::vector<uint32_t> full(land::kCanyonWide, 0);
    const auto& spots = physics_.spots();
    const auto& objects = physics_.objects();
    for (ObjectId i = 0; i < objects.size(); ++i) {
        if (std::abs(spots[i].pos.z - land::kDam) > 3.6f || std::abs(spots[i].pos.x - land::kRiver) > 34 || !objects[i].alive || !destruction_.isStanding(i) || destruction_.siteOf(i) != dam_) continue;
        const Object& o = objects[i];
        const glm::vec3 h = o.desc.shape == ShapeKind::Cell ? glm::vec3(spots[i].across * 0.5f) : o.desc.size * 0.5f, p = o.curr.pos;
        if (p.y < 0) continue;
        for (int c = 0; c < land::kCanyonWide; ++c) {
            const float x = lake.lo.x + lake.step * (static_cast<float>(c) + 0.5f);
            if (std::abs(x - p.x) > h.x - 0.2f) continue;
            for (int s = 0; s < kSlots; ++s) if (const float y = (static_cast<float>(s) + 0.5f) * slot; std::abs(y - p.y) < h.y) full[static_cast<size_t>(c)] |= 1u << s;
        }
    }
    if (rock_.empty()) for (uint32_t f : full) rock_.push_back(~f);
    for (size_t c = 0; c < full.size(); ++c) full[c] |= rock_[c];
    bool open = false;
    for (int c = 0; c < land::kCanyonWide; ++c) {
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
        fill();
        for (size_t c = lake.cell(0, kDamRow); c < lake.deep.size(); ++c) lake.deep[c] = 0;
        lake.still();
        broken_ = false;
        ++version;
        blow_ = 45;
        return "The dam is mended, the lake is full, and here it goes again";
    }
    blow_ = 1;
    return "The dam of Red Canyon is breaking!";
}

float Slides::shaking(glm::vec3 at) const {
    float s = 0;
    if (const Flow* f = &lake; f->awake && f->speed > 4) if (const auto m = loudest(*f)) s = std::max(s, std::clamp(1.1f - glm::distance(at, *m) / 130, 0.0f, 1.0f) * std::min(0.45f, f->speed * 0.02f));
    if (age_ > kComes) if (const auto m = roaring(at)) s = std::max(s, 0.5f * std::clamp(1.15f - glm::distance(at, *m) / 110, 0.0f, 1.0f));
    // The mountain trembles before it breaks out, and as long as it pours.
    if (fire_ >= 0 && fire_ < kPours + 6) {
        const float near = std::clamp(1.2f - glm::distance(glm::vec2(at.x, at.z), land::kCrater) / 420, 0.0f, 1.0f);
        s = std::max(s, near * (fire_ < kBlast ? 0.12f + 0.07f * fire_ : 0.10f + 0.8f * std::exp(-0.7f * (fire_ - kBlast))));
    }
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
        if (&f != &lava) std::fill(f.rough.begin(), f.rough.end(), 0.0f);
        const auto& spots = physics_.spots();
        for (ObjectId i = 0; i < spots.size(); ++i) {
            if (!objects[i].alive || (!objects[i].desc.structural && !objects[i].desc.dynamic)) continue;
            const auto c = f.find({spots[i].pos.x, spots[i].pos.z});
            if (!c || f.deep[*c] < 0.2f) continue;
            const float low = spots[i].pos.y - spots[i].reach * 0.5f;
            if (low > f.bed[*c] + f.deep[*c] + 0.4f) continue;
            if (&f != &lava && objects[i].desc.structural && destruction_.siteOf(i) != dam_) f.rough[*c] = std::min(0.05f, f.rough[*c] + 0.0012f * std::min(4.0f, spots[i].across * spots[i].reach));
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
    for (int n = &f == &bay ? 26 : &f == &lava ? 4 : 9; n > 0; --n) {              // the wave comes in on a front of half a mile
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
        if (speed < (&f == &lava ? 0.12f : 1.6f)) continue;
        const glm::vec3 dir(v.x / speed, 0, v.y / speed);
        const bool dam = destruction_.siteOf(i) == dam_ && dam_ >= 0;
        const float face = std::max(s.x, s.z) * std::min(s.y, 3.0f), thrust = (0.5f * speed * speed + 4.9f * std::min(f.deep[*c], 6.0f)) * f.style.dense * 1.5f;     // pascals
        if (o->desc.mat == MaterialId::Glass) destruction_.hit(i, at, dir, 60 * speed, 4);
        else if (dam) { if (speed > 3 && random() < 0.35f) destruction_.hit(i, at + glm::vec3(0, 0, -2), glm::vec3(0, 0, 1), 9.0e5f, 3); }          // the hole widens
        else if (!destruction_.pull(i, dir, thrust * face) && o->desc.mat != MaterialId::Steel && random() < 0.3f) destruction_.hit(i, at, dir, 38.0f * speed * speed * std::min(4.0f, face), 3);
    }
}

void Slides::step() {
    ++tick_;
    if (age_ >= 0) sea();
    if (fire_ >= 0) burn();
    if (blow_ > 0 && --blow_ == 0) {                         // charges at the foot and halfway up of the dam
        for (float x : {-9.0f, 0.0f, 9.0f}) destruction_.explode({land::kRiver + x, 4.2f, land::kDam + 3.4f}, 15);
        for (float x : {-3.0f, 3.0f}) destruction_.explode({land::kRiver + x, 12, land::kDam + 2.6f}, 13);
    }
    if (tick_ % 20 == 0 && dam_ >= 0) lookAtDam();
    // The water. Twice the time in every other step is accurate enough.
    if (lake.awake && tick_ % 2 == 0) {
        lake.run(2 * dt, 9.81f);
        double wet = 0;
        const float whole = broken_ ? 0 : 0.05f;                                               // the dam stands again: what is left dries up
        for (size_t c = lake.cell(0, kDamRow + 1); c < lake.deep.size(); ++c) if (float& d = lake.deep[c]; d > 0) {
            if (drain_[c].sea) d *= 1 - 0.8f * 2 * dt;       // it spreads in the sea
            d = std::max(0.0f, d - std::max(whole, drain_[c].sinks) * 2 * dt);                  // the ground takes some of it
            if (!drain_[c].sea) wet += d;
        }
        ++version;
        still_ = lake.speed < 0.25f && wet < 60 ? still_ + 1 : 0;
        if (still_ > 60) { still_ = 0; if (!broken_) lake.still(); else if (lake.speed < 0.05f) lake.awake = false; }
    }
    if (lake.awake) press(lake, nearLake_); else nearLake_.clear();
    if (!broken_ && tick_ % 6 == 0) {                        // a whole dam: the lake fills up again
        const float level = lake.top({land::kRiver, -230});
        if (level < land::kLake - 0.05f) {
            const float to = std::min(land::kLake, level + 0.09f);
            for (int j = 0; j < kDamRow; ++j) for (int i = 0; i < land::kCanyonWide; ++i) { const size_t c = lake.cell(i, j); if (lake.bed[c] < to) lake.deep[c] = std::max(lake.deep[c], to - lake.bed[c]); }
            ++version;
        }
    }
}
} // namespace fr
