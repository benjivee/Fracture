// The new half of the city: it stands, its tallest tower can be brought down, and the pool can be swum in and left again.
#include "game/district.h"
#include "game/water.h"
#include "player/player.h"
#include <algorithm>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct East {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Fire f{p, d};
    Water w{p, f};
    East() { k.build(); for (auto& q : k.pools()) w.add(q); }
    ~East() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { k.step(); w.step(); p.step(); d.step(); } }
    int site(std::string_view n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
};
bool east(glm::vec3 c) { return c.z > District::kCityLo.y && (c.x > District::kCityHi.x || (c.x > District::kEastLo.x && c.z > District::kCityHi.y)); }
}

TEST_CASE("the new half of the city stands still, and nothing in it is overloaded") {
    East e;
    const std::vector<int> before = e.d.missing();           // what is loose from the start counts as missing: cars, furniture
    int planned = 0, houses = 0;
    e.run(8);
    for (size_t i = 0; i < e.d.sites().size(); ++i) {
        const auto& s = e.d.sites()[i];
        if (!east(s.centre) || !s.planned) continue;
        const int lost = e.d.missing(static_cast<int>(i)) - before[i];
        planned += s.planned;
        if (before[i] && !lost) continue;
        houses += s.planned > 60;
        if (s.planned > 60 || s.worst > 0.8f || lost) std::printf("  %-18s %5d parts, load %.2f, lost %d\n", s.name.c_str(), s.planned, double(s.worst), lost);
        CHECK_MESSAGE(lost == 0, s.name);
        CHECK_MESSAGE(s.worst < 0.90f, s.name);
    }
    int all = 0;
    for (const auto& o : e.p.objects()) all += o.alive;
    std::printf("  %d parts in %d buildings, %d objects in the world, %d moving\n", planned, houses, all, e.p.movingCount());
    CHECK(houses >= 27);
    CHECK(e.p.movingCount() < 60);
    CHECK_FALSE(e.p.crowded());
}

TEST_CASE("the tallest tower comes down when its columns go") {
    East e;
    const int t = e.site("Expanse tower");
    REQUIRE(t >= 0);
    float top = 0;
    for (const auto& o : e.p.objects()) if (o.alive && glm::distance(glm::vec2(o.curr.pos.x, o.curr.pos.z), glm::vec2(530, 5)) < 12) top = std::max(top, o.curr.pos.y);
    std::printf("  %.0f m high\n", double(top));
    CHECK(top > 170);
    for (float x : {-8.0f, 0.0f, 8.0f}) for (float z : {-8.0f, 0.0f, 8.0f}) e.d.explode({530 + x, 1.5f, 5 + z}, 12);
    e.run(25);
    std::printf("  lost %d of %d\n", e.d.missing(t), e.d.sites()[size_t(t)].planned);
    CHECK(e.d.missing(t) > e.d.sites()[size_t(t)].planned / 2);
}

TEST_CASE("the pool can be swum in, and its steps lead out") {
    East e;
    Player me(e.p);
    me.teleport({646, 0.4f, -53}, 1.5707963f, 0);            // over the deep end, looking to the shallow one in the west
    MoveInput in;
    in.move = {0, 1};
    float low = 9;
    for (int i = 0; i < 60 * 25 && me.feet(1).x > 624; ++i) {
        me.water = e.w.level(me.feet(1));
        me.step(in);
        e.p.step();
        low = std::min(low, me.feet(1).y);
    }
    std::printf("  down to %.1f, then at x %.1f, height %.2f\n", double(low), double(me.feet(1).x), double(me.feet(1).y));
    CHECK(low < -1);
    CHECK(me.feet(1).x < 625);
    CHECK(me.feet(1).y > -0.1f);
}
