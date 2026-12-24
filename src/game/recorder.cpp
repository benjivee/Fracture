#include "game/recorder.h"
#include <algorithm>
#include <cmath>

namespace fr {
static void pack(const glm::quat& q, int16_t* to) {
    const float v[4] = {q.w, q.x, q.y, q.z};
    for (int i = 0; i < 4; ++i) to[i] = static_cast<int16_t>(std::lround(std::clamp(v[i], -1.0f, 1.0f) * 32767));
}
static glm::quat unpack(const int16_t* v) { return glm::normalize(glm::quat(v[0], v[1], v[2], v[3])); }

void Recorder::World::apply(const Tick& t) {
    for (ObjectId id : moved) if (id < objects.size()) objects[id].prev = objects[id].curr;
    moved.clear();
    for (ObjectId id : t.gone) if (id < objects.size()) objects[id].alive = false;
    for (const auto& [id, o] : t.made) {
        if (objects.size() <= id) { objects.resize(id + 1); spots.resize(id + 1); soot.resize(id + 1, 0); }
        if (!objects[id].alive) soot[id] = 0;
        objects[id] = o;
        const glm::vec3 e = o.desc.size;
        spots[id] = {o.curr.pos, std::max({e.x, e.y, e.z}), std::max(std::min(e.x, e.y), std::min(std::max(e.x, e.y), e.z))};
    }
    for (const Pose& p : t.poses) if (p.id < objects.size()) {
        Object& o = objects[p.id];
        o.curr = {p.pos, unpack(p.rot)};
        spots[p.id].pos = p.pos;
        moved.push_back(p.id);
    }
    for (ObjectId id : t.burning) if (id < soot.size()) soot[id] = std::min(1.0f, soot[id] + 0.008f);
}

void Recorder::step(const Physics& p, const Destruction& d, const Fire& f, const Garage& g, const Disasters& x, const Walker& w) {
    if (p.era() != era_) {                                   // the world was built again: start over
        judge();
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
        peak_ = steps_ = 0;
        lost_ = 0;
        for (int n : d.missing()) lost_ += n;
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
    t->vehicles = g.vehicles();
    t->ropes = p.ropes();
    t->tornado = x.tornado();
    for (const auto& m : x.meteors()) if (m.wait <= 0) {
        t->meteors.push_back(m);
        t->meteors.back().prev = m.pos - m.vel * (static_cast<float>(kEvery) * Physics::kStep);
    }
    t->walker = w;
    t->cues = std::exchange(cues, {});
    if (number_ % 10 == 0) { lost_ = 0; for (int n : d.missing()) lost_ += n; }
    t->lost = lost_;
    bytes_ += t->bytes();
    ticks_.push_back(std::move(t));
    while (static_cast<int>(ticks_.size()) > kLongest || (bytes_ > kMostBytes && ticks_.size() > 60)) {
        start_.apply(*ticks_.front());
        bytes_ -= ticks_.front()->bytes();
        ticks_.pop_front();
    }
    if (number_ % 10 == 0) {                                 // how much came down in the last ten seconds?
        const size_t n = ticks_.size(), back = std::min<size_t>(n, 10 * kRate);
        const int fell = lost_ - ticks_[n - back]->lost;
        if (fell > peak_) { peak_ = fell; peakAt_ = number_; }
        else if (peak_ > 0 && number_ - peakAt_ >= 4 * kRate) judge();
    }
}

// The collapse is over, or the world is about to be built again. Is it the biggest one so far?
void Recorder::judge() {
    const int fell = std::exchange(peak_, 0);
    if (fell < 12 || (best_ && fell <= best_->lost) || ticks_.empty()) return;
    const size_t n = ticks_.size(), since = std::min<size_t>(number_ - peakAt_ + 12 * kRate, n);
    best_ = cut(n - since, n);
    news_ = true;
}

std::shared_ptr<const Recorder::Clip> Recorder::last() const { return ticks_.size() < 15 ? nullptr : cut(0, ticks_.size()); }

std::shared_ptr<const Recorder::Clip> Recorder::cut(size_t a, size_t b) const {
    auto c = std::make_shared<Clip>();
    c->start = start_;
    for (size_t i = 0; i < a; ++i) c->start.apply(*ticks_[i]);
    c->ticks.assign(ticks_.begin() + static_cast<long>(a), ticks_.begin() + static_cast<long>(b));
    const auto& t = c->ticks;
    // The middle of everything that broke, each piece counted by its volume.
    glm::vec3 sum(0);
    float weight = 0;
    int first = -1;
    auto pieces = [&](auto&& use) {
        for (const auto& k : t) for (const auto& [id, o] : k->made) if (o.debris) use(o.curr.pos, std::clamp(o.desc.size.x * o.desc.size.y * o.desc.size.z, 0.001f, 2.0f));
    };
    pieces([&](glm::vec3 at, float w) { sum += at * w; weight += w; });
    for (size_t i = 0; i < t.size() && first < 0; ++i) {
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
    c->from = first >= 0 ? std::max(0, first - kRate) : std::max(0, static_cast<int>(t.size()) - 10 * kRate);
    c->lost = t.back()->lost - t.front()->lost;
    return c;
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
