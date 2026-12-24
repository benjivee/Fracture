// What the weather does to the world: wind, rain, lightning, and that a calm city stays as it is.
#include "game/district.h"
#include "game/garage.h"
#include "game/weather.h"
#include <doctest.h>
#include <cstdio>
#include <set>

using namespace fr;

namespace {
struct Sky {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Weather w{p, d, f};
    Sky() { city.build(); w.changes = false; }
    ~Sky() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { w.step({130, 1, 32}); p.step(); d.step(); f.step(); } }
    ObjectId box(glm::vec3 at, MaterialId m, glm::vec3 size, float fill = 1) {
        ObjectDesc o;
        o.mat = m; o.size = size; o.fill = fill; o.at.pos = at;
        return p.add(o);
    }
};
}

TEST_CASE("each kind of weather arrives, and leaves again") {
    Sky s;
    for (WeatherKind k : {WeatherKind::Cloudy, WeatherKind::Rain, WeatherKind::Storm, WeatherKind::Fog, WeatherKind::Snow}) {
        s.w.set(k);
        for (int i = 0; i < 60 * 50; ++i) s.w.step({130, 1, 32});
        const Weather::State& n = s.w.now();
        std::printf("  %-7s cover %.2f fog %.2f rain %.2f snow %.2f wind %.0f wet %.2f white %.2f grip %.2f\n", Weather::kNames[int(k)], double(n.cover), double(n.fog), double(n.rain), double(n.snow), double(n.wind), double(n.wet), double(n.white), double(s.w.grip()));
        CHECK(n.cover > 0.7f);
        CHECK((n.rain > 0.5f) == (k == WeatherKind::Rain || k == WeatherKind::Storm));
        CHECK((n.snow > 0.5f) == (k == WeatherKind::Snow));
        CHECK((n.fog > 0.9f) == (k == WeatherKind::Fog));
    }
    s.w.set(WeatherKind::Clear);
    for (int i = 0; i < 60 * 120; ++i) s.w.step({130, 1, 32});
    CHECK(s.w.now().wet == 0);
    CHECK(s.w.now().white == 0);
    CHECK(s.w.grip() == 1);
}

TEST_CASE("the city stands through rain, snow and an ordinary storm") {
    Sky s;
    s.w.set(WeatherKind::Storm, true);
    s.run(40);
    int standing = 0, planned = 0;
    for (const auto& b : s.d.sites()) if (!b.small) { standing += b.standing; planned += b.planned; }
    std::printf("  after forty seconds of storm %d of %d parts stand\n", standing, planned);
    CHECK(planned - standing < planned / 50);                // lightning may break a few
}

TEST_CASE("wind moves light things, a gale moves heavy ones and pushes windows in") {
    Sky s;
    const glm::vec3 spot(134, 0.6f, 33);
    s.w.set(WeatherKind::Clear, true);
    const ObjectId light = s.box(spot, MaterialId::Plastic, glm::vec3(0.8f), 0.03f);
    s.run(4);
    const glm::vec3 a = s.p.get(light)->curr.pos;
    CHECK(glm::distance(a, spot) < 0.4f);                    // a breeze does nothing
    s.w.set(WeatherKind::Storm, true);
    s.run(6);
    REQUIRE(s.p.get(light));
    const float moved = glm::distance(s.p.get(light)->curr.pos, a);
    const ObjectId crate = s.box({128, 0.6f, 33}, MaterialId::Wood, glm::vec3(1.0f), 0.2f);
    s.run(4);
    const float before = glm::distance(s.p.get(crate)->curr.pos, {128, 0.5f, 33});
    s.d.takeNoises();
    s.w.force = 5;
    int panes = 0;
    for (int i = 0; i < 80; ++i) { s.run(0.1f); for (const Noise& n : s.d.takeNoises()) panes += n.kind == Noise::Break && n.mat == MaterialId::Glass; }
    const Object* o = s.p.get(crate);
    std::printf("  storm: a light box %.1f m, a crate %.1f m. Gale: the crate %.1f m, %d windows gone\n", double(moved), double(before), o ? double(glm::distance(o->curr.pos, {128, 0.5f, 33})) : 999.0, panes);
    CHECK(moved > 3);
    CHECK((!o || glm::distance(o->curr.pos, {128, 0.5f, 33}) > 3));
    CHECK(panes > 5);
}

TEST_CASE("rain puts out a fire in the open, a roof keeps it burning") {
    for (const bool roof : {false, true}) {
        Sky s;
        const glm::vec3 at(134, 0.5f, 33);
        const ObjectId log = s.box(at, MaterialId::Wood, glm::vec3(1.0f));
        if (roof) { ObjectDesc o; o.size = {6, 0.3f, 6}; o.dynamic = false; o.at.pos = {134, 3, 33}; s.p.add(o); }
        s.run(0.5f);
        s.f.heat(log, 1.5f);
        CHECK(s.f.burns(log));
        s.w.set(WeatherKind::Rain, true);
        s.run(6);
        CHECK(s.f.burns(log) == roof);
    }
}

TEST_CASE("lightning strikes something high and does damage, but not on a job") {
    Sky s;
    glm::vec3 at{0};
    float top = 0;
    for (int i = 0; i < 12; ++i) { at = s.w.strike({300, 1, 32}, 120); top = std::max(top, at.y); s.run(0.1f); }
    std::printf("  highest strike at %.0f m\n", double(top));
    CHECK(top > 40);
    CHECK(s.w.takeBolts().size() >= 12);
    CHECK(s.w.flash() >= 0);
    auto breaks = [](Sky& k) { int n = 0; for (const Noise& q : k.d.takeNoises()) n += q.kind == Noise::Break; return n; };
    CHECK(breaks(s) > 0);
    Sky t;
    t.w.calm = true;
    t.w.force = 5;
    t.w.set(WeatherKind::Storm, true);
    t.d.takeNoises();
    t.run(15);
    CHECK(breaks(t) == 0);
}

TEST_CASE("by itself the weather changes, and every kind comes round") {
    Sky s;
    s.w.changes = true;
    s.w.calm = false;
    std::set<WeatherKind> seen;
    WeatherKind was = s.w.kind();
    int turns = 0;
    s.d.clear(); s.p.clear();                                // an empty world: only the sky counts here
    for (int i = 0; i < 60 * 3600 * 3; ++i) { s.w.step({0, 0, 0}); seen.insert(s.w.kind()); turns += s.w.kind() != was; was = s.w.kind(); }
    std::printf("  %d changes in three hours, %d kinds\n", turns, int(seen.size()));
    CHECK(seen.size() == size_t(WeatherKind::Count));
    CHECK(turns > 50);
}
