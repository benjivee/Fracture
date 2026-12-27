#include "game/film.h"
#include "destruction/patterns.h"
#include <cmath>
#include <cstring>
#include <set>
#include <stdexcept>
#include <unordered_map>

namespace fr {
namespace {
constexpr uint32_t kMark = 0x4d4c4946, kVersion = 4;         // "FILM"

struct Out {
    static constexpr bool reading = false;
    std::vector<uint8_t> b;
    std::unordered_map<std::string, uint32_t> words;
    void raw(const void* p, size_t n) { const auto* c = static_cast<const uint8_t*>(p); b.insert(b.end(), c, c + n); }
    void count(uint32_t& n) { uint32_t v = n; while (v > 127) { b.push_back(static_cast<uint8_t>(v | 128)); v >>= 7; } b.push_back(static_cast<uint8_t>(v)); }
    void word(const char*& w) {                              // each word is written once, then only its number
        const auto [it, fresh] = words.try_emplace(w, static_cast<uint32_t>(words.size()));
        uint32_t k = it->second;
        count(k);
        if (!fresh) return;
        uint32_t n = static_cast<uint32_t>(it->first.size());
        count(n);
        raw(it->first.data(), n);
    }
};
struct In {
    static constexpr bool reading = true;
    std::span<const uint8_t> b;
    size_t at = 0;
    std::vector<const char*> words;
    void need(size_t n) const { if (n > b.size() - at) throw std::runtime_error("damaged recording"); }
    void raw(void* p, size_t n) { need(n); std::memcpy(p, b.data() + at, n); at += n; }
    void count(uint32_t& n) {
        n = 0;
        for (int s = 0; s < 35; s += 7) { need(1); const uint8_t v = b[at++]; n |= static_cast<uint32_t>(v & 127) << s; if (v < 128) return; }
        throw std::runtime_error("damaged recording");
    }
    void word(const char*& w) {
        static std::set<std::string> kept;                   // names live as long as the game, like those in the code
        uint32_t k = 0, n = 0;
        count(k);
        if (k > words.size()) throw std::runtime_error("damaged recording");
        if (k == words.size()) { count(n); need(n); words.push_back(kept.emplace(reinterpret_cast<const char*>(b.data() + at), n).first->c_str()); at += n; }
        w = words[k];
    }
};

// One list of fields for both directions, so that writing and reading cannot disagree.
template <class S> void f(S& s, float& v) { s.raw(&v, 4); }
template <class S> void f(S& s, int& v) { uint32_t u = (static_cast<uint32_t>(v) << 1) ^ static_cast<uint32_t>(v >> 31); s.count(u); v = static_cast<int>((u >> 1) ^ (~(u & 1) + 1)); }
template <class S> void f(S& s, uint32_t& v) { s.count(v); }
template <class S> void f(S& s, bool& v) { uint8_t u = v; s.raw(&u, 1); v = u != 0; }
template <class S> void f(S& s, glm::vec2& v) { s.raw(&v, 8); }
template <class S> void f(S& s, glm::vec3& v) { s.raw(&v, 12); }
template <class S> void f(S& s, glm::vec4& v) { s.raw(&v, 16); }
template <class S> void f(S& s, glm::quat& q) { f(s, q.w); f(s, q.x); f(s, q.y); f(s, q.z); }
template <class S> void f(S& s, Transform& t) { f(s, t.pos); f(s, t.rot); }
template <class S, class E> requires std::is_enum_v<E> void f(S& s, E& e) { int v = static_cast<int>(e); f(s, v); e = static_cast<E>(v); }
template <class S, class T, class F> void list(S& s, std::vector<T>& v, F&& each) {
    uint32_t n = static_cast<uint32_t>(v.size());
    s.count(n);
    if constexpr (S::reading) { s.need(n); v.resize(n); }    // each takes a byte at least, so a damaged number cannot ask for all the memory
    for (T& x : v) each(x);
}
template <class S> void f(S& s, ObjectDesc& d) {
    s.word(d.name);
    f(s, d.shape); f(s, d.size); f(s, d.mat); f(s, d.fill); f(s, d.tint); f(s, d.surface); f(s, d.uvScale); f(s, d.dynamic); f(s, d.structural); f(s, d.profile);
    f(s, d.word); int hidden = d.inside | d.model << 8; f(s, hidden); d.inside = hidden & 255; d.model = std::min(hidden >> 8 & 255, kAirModel + airPieces() - 1); f(s, d.buoy); f(s, d.sheet); f(s, d.light); f(s, d.cell); f(s, d.bend); f(s, d.armour);
    if (d.shape == ShapeKind::Cell && d.cell >= cellMeshCount()) { d.cell = -1; d.shape = ShapeKind::Box; }           // cut in a way this version does not know
}
template <class S> void f(S& s, Object& o) { f(s, o.alive); if (!o.alive) return; f(s, o.desc); f(s, o.curr); f(s, o.mass); f(s, o.spawned); f(s, o.debris); f(s, o.damage); if constexpr (S::reading) o.prev = o.curr; }
template <class S> void f(S& s, Walker& w) { f(s, w.feet); f(s, w.velocity); f(s, w.eye); f(s, w.yaw); f(s, w.bodyYaw); f(s, w.pitch); f(s, w.stride); f(s, w.crouch); f(s, w.ground); f(s, w.carry); f(s, w.riding); }
template <class S> void f(S& s, Cue& c) { f(s, c.kind); f(s, c.what); f(s, c.count); f(s, c.blast); f(s, c.at); f(s, c.speed); f(s, c.size); f(s, c.life); f(s, c.color); }
template <class S> void f(S& s, Garage::Vehicle& v) {
    const char* name = v.model ? v.model->name : "";
    s.word(name);
    if constexpr (S::reading) for (int k = 0; k < static_cast<int>(VehicleKind::All); ++k) if (!std::strcmp(vehicleModel(static_cast<VehicleKind>(k)).name, name)) v.model = &vehicleModel(static_cast<VehicleKind>(k));
    f(s, v.frame); f(s, v.turn);
    list(s, v.wheels, [&](auto& w) { f(s, w.drop); f(s, w.before); f(s, w.spin); f(s, w.load); });
    f(s, v.steer); f(s, v.run[0]); f(s, v.run[1]); f(s, v.boosting); f(s, v.grounded); f(s, v.aim); f(s, v.rise); f(s, v.rotor); f(s, v.power); f(s, v.bank); f(s, v.ball); f(s, v.cable); f(s, v.away);
}
// Where things are, thirty times a second, is most of a recording: to the millimetre, and only how much it changed.
struct Last { int pos[3] = {}, rot[4] = {}; };
template <class S> void f(S& s, Recorder::Pose& p, uint32_t& before, std::vector<Last>& last) {
    int step = static_cast<int>(p.id - before);
    f(s, step);
    if constexpr (S::reading) p.id = before + static_cast<uint32_t>(step);
    before = p.id;
    if (p.id >= 1u << 24) throw std::runtime_error("damaged recording");
    if (last.size() <= p.id) last.resize(p.id + 1024);
    Last& l = last[p.id];
    for (int i = 0; i < 3; ++i) { int d = static_cast<int>(std::lround(p.pos[i] * 1000)) - l.pos[i]; f(s, d); l.pos[i] += d; p.pos[i] = static_cast<float>(l.pos[i]) * 0.001f; }
    for (int i = 0; i < 4; ++i) { int d = (p.rot[i] >> 2) - l.rot[i]; f(s, d); l.rot[i] += d; p.rot[i] = static_cast<int16_t>(l.rot[i] * 4); }
}
struct Shared { std::shared_ptr<const std::vector<Garage::Vehicle>> cars; std::vector<Last> last; std::shared_ptr<const std::vector<uint8_t>> sheets[3]; uint32_t version = kVersion; };
template <class S> void f(S& s, Recorder::Tick& t, Shared& a) {
    uint32_t before = 0;
    list(s, t.poses, [&](auto& p) { f(s, p, before, a.last); });
    list(s, t.gone, [&](auto& id) { f(s, id); });
    list(s, t.burning, [&](auto& id) { f(s, id); });
    list(s, t.made, [&](auto& m) { f(s, m.first); f(s, m.second); });
    list(s, t.cues, [&](auto& c) { f(s, c); });
    bool other = t.vehicles != a.cars;
    f(s, other);
    if (other) {
        std::vector<Garage::Vehicle> v;
        if (!S::reading && t.vehicles) v = *t.vehicles;
        list(s, v, [&](auto& x) { f(s, x); });
        if (a.version > 3) for (Garage::Vehicle& x : v) { f(s, x.burner); f(s, x.cruise); }      // the flame and the white cone of a jet
        if constexpr (S::reading) { std::erase_if(v, [](const auto& x) { return !x.model; }); t.vehicles = std::make_shared<const std::vector<Garage::Vehicle>>(std::move(v)); }
        a.cars = t.vehicles;
    } else if constexpr (S::reading) t.vehicles = a.cars;
    list(s, t.ropes, [&](auto& r) { f(s, r.object); f(s, r.anchor); f(s, r.length); });
    bool storm = t.tornado.has_value();
    f(s, storm);
    if (storm) { if (!t.tornado) t.tornado.emplace(); f(s, t.tornado->at); f(s, t.tornado->goal); f(s, t.tornado->left); f(s, t.tornado->age); }
    list(s, t.meteors, [&](auto& m) { f(s, m.pos); f(s, m.prev); f(s, m.vel); f(s, m.size); });
    list(s, t.nukes, [&](auto& n) { f(s, n.pos); f(s, n.prev); f(s, n.vel); });
    list(s, t.clouds, [&](auto& c) { f(s, c.at); f(s, c.age); });
    list(s, t.scars, [&](auto& p) { f(s, p); });
    // Water and snow, since version 2, and lava, since version 3: how much each square changed, with runs of squares that did not.
    if (a.version > 1) for (int k = 0; k < (a.version > 2 ? 3 : 2); ++k) {
        bool changed = t.sheets[k] != a.sheets[k];
        f(s, changed);
        if (!changed) { if constexpr (S::reading) t.sheets[k] = a.sheets[k]; continue; }
        std::vector<uint8_t> now = !S::reading && t.sheets[k] ? *t.sheets[k] : std::vector<uint8_t>();
        uint32_t n = static_cast<uint32_t>(now.size());
        s.count(n);
        if (n > 1u << 16) throw std::runtime_error("damaged recording");
        now.resize(n);
        const std::vector<uint8_t> none, &old = a.sheets[k] && a.sheets[k]->size() == n ? *a.sheets[k] : none;
        for (uint32_t i = 0; i < n;) {
            uint32_t same = 0;
            if (!S::reading) while (i + same < n && now[i + same] == (old.empty() ? 0 : old[i + same])) ++same;
            s.count(same);
            if (same > n - i) throw std::runtime_error("damaged recording");
            for (; same; --same, ++i) now[i] = old.empty() ? 0 : old[i];
            if (i == n) break;
            uint8_t d = static_cast<uint8_t>(now[i] - (old.empty() ? 0 : old[i]));
            s.raw(&d, 1);
            now[i] = static_cast<uint8_t>((old.empty() ? 0 : old[i]) + d);
            ++i;
        }
        if constexpr (S::reading) t.sheets[k] = n ? std::make_shared<const std::vector<uint8_t>>(std::move(now)) : nullptr;         // the wave is over
        a.sheets[k] = t.sheets[k];
    }
    f(s, t.walker); f(s, t.lost); f(s, t.fresh);
}
template <class S> uint32_t head(S& s, Recorder::Clip& c, uint32_t& ticks) {
    uint32_t mark = kMark, version = kVersion;
    s.raw(&mark, 4);
    s.raw(&version, 4);
    if (mark != kMark || version > kVersion) throw std::runtime_error("not a recording this version can read");
    list(s, c.start.objects, [&](auto& o) { f(s, o); });
    list(s, c.start.soot, [&](auto& v) { f(s, v); });
    f(s, c.from); f(s, c.lost); f(s, c.middle); f(s, c.spread);
    list(s, c.focus, [&](auto& v) { f(s, v); });
    s.count(ticks);
    return version;
}
} // namespace

std::vector<uint8_t> toBytes(const Recorder::Clip& c) {
    Out s;
    Recorder::Clip top;                                      // everything but the records, which are shared and stay as they are
    top.start.objects = c.start.objects;
    top.start.soot = c.start.soot;
    top.from = c.from;
    top.lost = c.lost;
    top.middle = c.middle;
    top.spread = c.spread;
    top.focus = c.focus;
    uint32_t n = static_cast<uint32_t>(c.ticks.size());
    head(s, top, n);
    Shared a;
    for (const auto& t : c.ticks) { Recorder::Tick copy = *t; f(s, copy, a); }
    return std::move(s.b);
}

std::shared_ptr<const Recorder::Clip> fromBytes(std::span<const uint8_t> b) {
    try {
        In s{b};
        auto c = std::make_shared<Recorder::Clip>();
        uint32_t n = 0;
        const uint32_t version = head(s, *c, n);
        s.need(n);
        c->start.soot.resize(c->start.objects.size(), 0);
        for (const Object& o : c->start.objects) c->start.spots.push_back(Recorder::spot(o));
        Shared a;
        a.version = version;
        for (uint32_t i = 0; i < n; ++i) { auto t = std::make_shared<Recorder::Tick>(); f(s, *t, a); c->ticks.push_back(std::move(t)); }
        if (c->ticks.empty()) return nullptr;
        c->from = std::clamp(c->from, 0, static_cast<int>(n) - 1);
        return c;
    } catch (const std::exception&) { return nullptr; }
}
} // namespace fr
