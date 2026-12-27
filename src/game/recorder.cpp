#include "game/recorder.h"
#include <algorithm>
#include <cmath>

namespace fr {
static void pack(const glm::quat& q, int16_t* to) {
    const float v[4] = {q.w, q.x, q.y, q.z};
    for (int i = 0; i < 4; ++i) to[i] = static_cast<int16_t>(std::lround(std::clamp(v[i], -1.0f, 1.0f) * 32767));
}
static bool same(const std::vector<Garage::Vehicle>& a, const std::vector<Garage::Vehicle>& b) {
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](const Garage::Vehicle& x, const Garage::Vehicle& y) {
        return x.frame == y.frame && x.steer == y.steer && x.run[0] == y.run[0] && x.run[1] == y.run[1] && x.boosting == y.boosting && x.aim == y.aim && x.rise == y.rise && x.rotor == y.rotor && x.power == y.power && x.burner == y.burner
            && (x.cruise == y.cruise || std::abs(x.cruise / Garage::kSound - 1) > 0.12f)          // how fast it is shows only near the speed of sound
            && std::equal(x.wheels.begin(), x.wheels.end(), y.wheels.begin(), y.wheels.end(), [](const auto& p, const auto& q) { return p.drop == q.drop && p.before == q.before && p.spin == q.spin; });
    });
}
static glm::quat unpack(const int16_t* v) { return glm::normalize(glm::quat(v[0], v[1], v[2], v[3])); }

Physics::Spot Recorder::spot(const Object& o) {
    const glm::vec3 e = o.desc.size;
    return {o.curr.pos, std::max({e.x, e.y, e.z}), std::max(std::min(e.x, e.y), std::min(std::max(e.x, e.y), e.z))};
}

void Recorder::World::apply(const Tick& t) {
    for (ObjectId id : moved) if (id < objects.size()) objects[id].prev = objects[id].curr;
    moved.clear();
    if (t.fresh) { objects.clear(); spots.clear(); soot.clear(); }
    for (ObjectId id : t.gone) if (id < objects.size()) objects[id].alive = false;
    for (const auto& [id, o] : t.made) {
        if (objects.size() <= id) { objects.resize(id + 1); spots.resize(id + 1); soot.resize(id + 1, 0); }
        if (!objects[id].alive) soot[id] = 0;
        objects[id] = o;
        spots[id] = spot(o);
    }
    for (const Pose& p : t.poses) if (p.id < objects.size()) {
        Object& o = objects[p.id];
        o.curr = {p.pos, unpack(p.rot)};
        spots[p.id].pos = p.pos;
        moved.push_back(p.id);
    }
    for (ObjectId id : t.burning) if (id < soot.size()) soot[id] = std::min(1.0f, soot[id] + 0.008f);
}

void Recorder::step(const Physics& p, const Destruction& d, const Fire& f, const Garage& g, const Disasters& x, const Walker& w, const Slides* sl) {
    if (p.era() != era_) {                                   // the world was built again: start over
        judge();
        const bool first = era_ < 0;
        era_ = p.era();
        p.takeTouched();
        start_ = {};
        start_.objects = p.objects();
        for (Object& o : start_.objects) { o.prev = o.curr; o.squash = 0; }
        start_.spots = p.spots();
        start_.soot.resize(start_.objects.size(), 0);
        ticks_.clear();
        before_.clear();
        mark_.clear();
        cues.clear();
        bytes_ = 0;
        steps_ = 0;
        lastAt_ = 0;
        losses_.clear();
        lost_ = 0;
        for (int n : d.missing()) lost_ += n;
        if (taping_ && !first) {                             // the recording goes on in the new world
            auto t = std::make_shared<Tick>();
            t->fresh = true;
            for (size_t i = 0; i < start_.objects.size(); ++i) if (start_.objects[i].alive) t->made.push_back({static_cast<ObjectId>(i), start_.objects[i]});
            t->walker = w;
            t->vehicles = cars_ = std::make_shared<const std::vector<Garage::Vehicle>>(g.vehicles());
            t->sheets[0] = sheet_;
            t->sheets[1] = surge_;
            t->sheets[2] = lava_;
            t->lost = lost_;
            tape(t);
        }
    }
    if (++steps_ % kEvery) return;
    ++number_;
    auto t = std::make_shared<Tick>();
    const auto& objects = p.objects();
    if (mark_.size() < objects.size()) mark_.resize(objects.size() + 512, 0);
    std::vector<ObjectId> touched = p.takeTouched();
    std::sort(touched.begin(), touched.end());
    touched.erase(std::unique(touched.begin(), touched.end()), touched.end());
    for (ObjectId id : touched) if (id < objects.size()) {
        const Object& o = objects[id];
        if (!o.alive) { t->gone.push_back(id); continue; }
        t->made.push_back({id, o});
        Object& copy = t->made.back().second;
        copy.prev = copy.curr;
        copy.squash = 0;
    }
    auto write = [&](ObjectId id) {
        if (id >= objects.size() || mark_[id] == number_ || !objects[id].alive) return;
        mark_[id] = number_;
        Pose k{id, objects[id].curr.pos, {}};
        pack(objects[id].curr.rot, k.rot);
        t->poses.push_back(k);
    };
    t->poses.reserve(p.movers().size() + 8);
    for (ObjectId id : p.movers()) write(id);
    const size_t awake = t->poses.size();
    for (ObjectId id : before_) write(id);                   // the place where something came to rest
    before_.resize(awake);
    for (size_t i = 0; i < awake; ++i) before_[i] = t->poses[i].id;
    for (const Fire::Flame& k : f.flames()) t->burning.push_back(k.id);
    if (!cars_ || !same(*cars_, g.vehicles())) {
        cars_ = std::make_shared<const std::vector<Garage::Vehicle>>(g.vehicles());
        for (const auto& v : *cars_) t->own += sizeof(v) + 16 + v.wheels.size() * sizeof(v.wheels[0]);
    }
    t->vehicles = cars_;
    // The moving water ten times a second. The replay fills in what lies between.
    if (sl) {
        if (sheetVersion_ != sl->version && (!sheet_ || number_ % 3 == 0)) {
            sheetVersion_ = sl->version;
            sheet_ = std::make_shared<const std::vector<uint8_t>>(sl->lake.pack());
            t->own += sheet_->size();
        }
        t->sheets[0] = sheet_;
        if (!sl->surging()) surge_ = nullptr;
        else if (surgeVersion_ != sl->bayVersion && (!surge_ || number_ % 3 == 0)) {
            surgeVersion_ = sl->bayVersion;
            surge_ = std::make_shared<const std::vector<uint8_t>>(sl->bay.pack());
            t->own += surge_->size();
        }
        t->sheets[1] = surge_;
        if (lavaVersion_ != sl->lavaVersion && (!lava_ || !sl->erupting() || number_ % 3 == 0)) {
            lavaVersion_ = sl->lavaVersion;
            lava_ = std::make_shared<const std::vector<uint8_t>>(sl->packLava());
            t->own += lava_->size();
        }
        t->sheets[2] = lava_;
    }
    t->ropes = p.ropes();
    t->tornado = x.tornado();
    for (const auto& m : x.meteors()) if (m.wait <= 0) {
        t->meteors.push_back(m);
        t->meteors.back().prev = m.pos - m.vel * (static_cast<float>(kEvery) * Physics::kStep);
    }
    t->nukes = x.nukes();
    for (auto& n : t->nukes) n.prev = n.pos - n.vel * (static_cast<float>(kEvery) * Physics::kStep);
    t->clouds = x.clouds();
    t->scars = x.scars();
    t->walker = w;
    t->cues = std::exchange(cues, {});
    if (number_ % 10 == 0) { lost_ = 0; for (int n : d.missing()) lost_ += n; }
    t->lost = lost_;
    bytes_ += t->bytes();
    if (taping_) tape(t);
    ticks_.push_back(std::move(t));
    // Older than a minute is forgotten, but not in the middle of a collapse.
    auto oldest = [&] { return number_ + 1 - static_cast<uint32_t>(ticks_.size()); };
    while ((static_cast<int>(ticks_.size()) > kLongest && (!eventAt_ || oldest() + kBefore < eventAt_)) || (bytes_ > kMostBytes && ticks_.size() > 60)) {
        start_.apply(*ticks_.front());
        bytes_ -= ticks_.front()->bytes();
        ticks_.pop_front();
    }
    if (number_ % 10 == 0) watch(d.missing());
}

// Is something coming down, and is it over? It is over when nothing breaks any more and what fell has come to rest.
void Recorder::watch(const std::vector<int>& missing) {
    const size_t n = ticks_.size();
    auto since = [&](int records) { return lost_ - ticks_[n - std::min<size_t>(n, static_cast<size_t>(records))]->lost; };
    if (!eventAt_) {
        losses_.push_back(missing);
        if (losses_.size() > 4) losses_.pop_front();
        if (since(kRate) < 3) return;
        eventAt_ = number_ - static_cast<uint32_t>(std::min<size_t>(n - 1, kRate));
        eventMost_ = 0;
        eventBase_ = losses_.front();
        eventBase_.resize(missing.size(), 0);
        losses_.clear();
        // A tower can lean for half a minute after its columns are gone. When it goes at last, that is still the same collapse.
        size_t worst = 0;
        for (size_t i = 0; i < missing.size(); ++i) if (missing[i] - eventBase_[i] > missing[worst] - eventBase_[worst]) worst = i;
        if (lastAt_ && number_ - lastEnd_ < 30 * kRate && lastAt_ >= number_ + 1 - static_cast<uint32_t>(n) && worst < lastBase_.size() && eventBase_[worst] > lastBase_[worst]) { eventAt_ = lastAt_; eventBase_ = lastBase_; }
        return;
    }
    const int moving = static_cast<int>(before_.size()), age = static_cast<int>(number_ - eventAt_);
    eventMost_ = std::max(eventMost_, moving);
    const bool still = moving <= std::max(12, eventMost_ / 12);
    if (age < 5 * kRate) return;
    if ((since(4 * kRate) < 3 && (still || since(8 * kRate) < 3)) || age > kEvent || bytes_ > kMostBytes / 10 * 9) judge();
}

// The collapse is over, or the world is about to be built again. Is it the biggest one so far?
void Recorder::judge() {
    const uint32_t began = std::exchange(eventAt_, 0);
    if (!began || ticks_.empty()) return;
    lastAt_ = began;
    lastEnd_ = number_;
    lastBase_ = eventBase_;
    const size_t n = ticks_.size(), back = std::min<size_t>(number_ - began + kBefore, n);
    const int fell = lost_ - ticks_[n - std::min<size_t>(number_ - began + 1, n)]->lost;
    if (fell < 12 || (best_ && fell <= best_->lost)) return;
    best_ = cut(n - back, n);
    news_ = true;
}

void Recorder::startTape() {
    tape_ = {};
    tape_.start = start_;
    for (const auto& t : ticks_) tape_.start.apply(*t);
    tape_.start.moved.clear();
    for (Object& o : tape_.start.objects) o.prev = o.curr;
    taping_ = true;
    full_ = false;
    tapeBytes_ = 0;
}

void Recorder::tape(const std::shared_ptr<const Tick>& t) {
    tape_.ticks.push_back(t);
    tapeBytes_ += t->bytes();
    size_t kept = 0;
    for (size_t b : tapeSizes_) kept += b;
    while (!tapes_.empty() && kept + tapeBytes_ > kTape) { kept -= tapeSizes_.front(); tapeSizes_.pop_front(); tapes_.pop_front(); }     // the new one is wanted more than the oldest
    if (tapeBytes_ > kTape) { stopTape(); full_ = true; }
}

bool Recorder::stopTape() {
    if (!taping_) return false;
    taping_ = false;
    if (tape_.ticks.size() < 15) { tape_ = {}; return false; }
    study(tape_);
    // Where to look: the middle of what breaks within the next seconds, or else the player.
    const auto& t = tape_.ticks;
    const size_t seconds = t.size() / kRate + 1;
    std::vector<glm::vec4> sum(seconds, glm::vec4(0));
    std::vector<float> wide(seconds, 0);
    for (size_t i = 0; i < t.size(); ++i) if (!t[i]->fresh) for (const auto& [id, o] : t[i]->made) if (o.debris)
        sum[i / kRate] += glm::vec4(o.curr.pos, 1) * std::clamp(o.desc.size.x * o.desc.size.y * o.desc.size.z, 0.001f, 2.0f);
    for (size_t k = 0; k < seconds; ++k) {
        glm::vec4 all(0);
        for (size_t j = k > 4 ? k - 4 : 0; j < std::min(seconds, k + 3); ++j) all += sum[j];
        const glm::vec3 eye = t[std::min(k * kRate, t.size() - 1)]->walker.eye;
        if (all.w < 0.2f) { tape_.focus.push_back({eye, 3}); continue; }
        const glm::vec3 mid = glm::vec3(all) / all.w;
        float far = 0;
        for (size_t j = k > 4 ? k - 4 : 0; j < std::min(seconds, k + 3); ++j) if (sum[j].w > 0) far = std::max(far, glm::distance(glm::vec3(sum[j]) / sum[j].w, mid));
        tape_.focus.push_back({mid, std::clamp(far + 6, 6.0f, 40.0f)});
    }
    tape_.from = 0;                                          // it was started on purpose, so all of it counts
    tape_.name = "Recording " + std::to_string(++tapeNumber_);
    tapes_.push_back(std::make_shared<const Clip>(std::move(tape_)));
    tapeSizes_.push_back(tapeBytes_);
    if (tapes_.size() > kTapes) { tapes_.pop_front(); tapeSizes_.pop_front(); }
    tape_ = {};
    return true;
}

void Recorder::drop(const std::shared_ptr<const Clip>& c) {
    for (size_t i = 0; i < tapes_.size(); ++i) if (tapes_[i] == c) { tapes_.erase(tapes_.begin() + static_cast<long>(i)); tapeSizes_.erase(tapeSizes_.begin() + static_cast<long>(i)); return; }
}

std::shared_ptr<const Recorder::Clip> Recorder::last() const {
    const size_t n = ticks_.size();
    return n < 15 ? nullptr : cut(n - std::min<size_t>(n, kLongest), n);
}

std::shared_ptr<const Recorder::Clip> Recorder::cut(size_t a, size_t b) const {
    auto c = std::make_shared<Clip>();
    c->start = start_;
    for (size_t i = 0; i < a; ++i) c->start.apply(*ticks_[i]);
    c->ticks.assign(ticks_.begin() + static_cast<long>(a), ticks_.begin() + static_cast<long>(b));
    study(*c);
    return c;
}

void Recorder::study(Clip& clip) {
    Clip* c = &clip;
    const auto& t = c->ticks;
    // The middle of everything that broke, each piece counted by its volume.
    glm::vec3 sum(0);
    float weight = 0;
    int first = -1;
    auto pieces = [&](auto&& use) {
        for (const auto& k : t) if (!k->fresh) for (const auto& [id, o] : k->made) if (o.debris) use(o.curr.pos, std::clamp(o.desc.size.x * o.desc.size.y * o.desc.size.z, 0.001f, 2.0f));
    };
    pieces([&](glm::vec3 at, float w) { sum += at * w; weight += w; });
    for (size_t i = 0; i < t.size() && first < 0; ++i) {
        if (t[i]->fresh) continue;
        size_t broke = 0;
        for (const auto& m : t[i]->made) broke += m.second.debris;
        if (broke >= 3 || t[i]->lost > t[0]->lost) first = static_cast<int>(i);
    }
    if (weight > 0) {
        c->middle = sum / weight;
        float wide = 0;
        pieces([&](glm::vec3 at, float w) { const glm::vec3 v = at - c->middle; wide += w * glm::dot(v, v); });
        c->spread = std::clamp(std::sqrt(wide / weight), 3.0f, 60.0f);
    } else c->middle = t.back()->walker.eye;
    // Start before the first thing that broke, or before the blast or the meteor that did it.
    int cause = first;
    for (int i = std::max(0, first - 6 * kRate); i < first; ++i) {
        const Tick& k = *t[static_cast<size_t>(i)];
        if (k.meteors.empty() && k.nukes.empty() && k.clouds.empty() && !k.tornado && std::none_of(k.cues.begin(), k.cues.end(), [](const Cue& q) { return q.kind == Cue::Flash || q.blast; })) continue;
        cause = i;
        break;
    }
    c->from = first >= 0 ? std::max(0, cause - 2 * kRate) : std::max(0, static_cast<int>(t.size()) - 10 * kRate);
    c->lost = t.back()->lost - t.front()->lost;
}

Playback::Playback(std::shared_ptr<const Recorder::Clip> c) : clip_(std::move(c)), now_(clip_->start) { go(0); }

int Playback::go(float at) {
    at_ = std::clamp(at, 0.0f, end());
    const int want = std::min(static_cast<int>(at_) + 2, static_cast<int>(clip_->ticks.size()));   // one ahead, to blend towards
    if (want < done_) { now_ = clip_->start; done_ = 0; }
    const int first = done_;
    while (done_ < want) now_.apply(*clip_->ticks[static_cast<size_t>(done_++)]);
    return first;
}
} // namespace fr
