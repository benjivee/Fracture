// Red Canyon and the country around it: the hills, the dam and the flood.
#include "game/meadow.h"
#include "game/district.h"
#include "game/film.h"
#include "game/slides.h"
#include "game/water.h"
#include "physics/climate.h"
#include "player/player.h"
#include <cstdio>
#include <doctest.h>

using namespace fr;

namespace {
struct Wild {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Water w{p, f};
    Slides s{p, d};
    Wild() { city.build(); for (auto& q : city.pools()) w.add(q); w.flows = {&s.lake}; s.reset(city.dam()); }
    ~Wild() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { city.step(); s.step(); w.step(); p.step(); d.step(); f.step(); } }
    void list(float x0, float x1, const std::vector<int>& before) {
        for (size_t i = 0; i < d.sites().size(); ++i) if (const auto& q = d.sites()[i]; q.centre.x > x0 && q.centre.x < x1 && q.planned && before[i] != d.missing()[i]) std::printf("  %-22s lost %d of %d\n", q.name.c_str(), d.missing()[i], q.planned);
    }
    std::vector<int> standing() const { return d.missing(); }
    int lost(float x0, float x1, const std::vector<int>& before) const { int n = 0; for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].centre.x > x0 && d.sites()[i].centre.x < x1) n += d.missing()[i] - before[i]; return n; }
};
}

TEST_CASE("Red Canyon stands still, and the lake stays where it is") {
    Wild w;
    int planned = 0;
    const auto before = w.standing();
    for (const auto& q : w.d.sites()) if (q.centre.x < -84) planned += q.planned;
    const double water = w.s.lake.volume();
    w.run(12);
    w.list(-400, -84, before);
    for (const auto& q : w.d.sites()) if (q.centre.x < -84 && q.worst > 0.6f) { std::printf("  %s load %.2f\n", q.name.c_str(), double(q.worst)); CHECK_MESSAGE(q.worst < 0.90f, q.name); }
    std::printf("canyon: %d parts, %d moving, lake %.0f of %.0f m3\n", planned, w.p.movingCount(), w.s.lake.volume(), water);
    CHECK(planned > 900);
    CHECK(w.lost(-400, -84, before) == 0);
    CHECK_FALSE(w.s.flooding());
    CHECK(w.s.lake.volume() == doctest::Approx(water).epsilon(0.01));
}

TEST_CASE("the player stands on every place in the hills, and nothing falls through them") {
    Wild w;
    Player me(w.p);
    for (const auto& q : w.city.places()) {
        if (q.at.x > -84) continue;
        const auto to = w.city.arrive(q);
        REQUIRE(to);
        me.teleport(to->at, to->yaw, to->pitch);
        for (int i = 0; i < 90; ++i) { me.step({}); w.p.step(); }
        CHECK_MESSAGE(glm::distance(me.feet(1), q.at) < 1.5f, std::string(q.name));
    }
    std::vector<ObjectId> balls;
    for (int i = 0; i < 40; ++i) {
        ObjectDesc o;
        o.shape = i % 2 ? ShapeKind::Sphere : ShapeKind::Box;
        o.size = glm::vec3(0.3f + 0.05f * static_cast<float>(i % 7));
        o.mat = MaterialId::Stone;
        const float x = i % 4 ? -70.0f + 3.6f * static_cast<float>(i) : -300.0f, z = i % 4 ? -270.0f + 4.0f * static_cast<float>(i) : -200.0f + 8.0f * static_cast<float>(i);
        o.at.pos = {x, land::height({x, z}) + 30, z};
        balls.push_back(w.p.add(o));
    }
    w.run(12);
    for (ObjectId i : balls) if (const Object* o = w.p.get(i)) CHECK(o->curr.pos.y > land::height({o->curr.pos.x, o->curr.pos.z}) - 0.4f);
}

TEST_CASE("the dam breaks, the flood tears at the town, and everything can be rebuilt") {
    Wild w;
    const auto before = w.standing();
    w.run(1);
    std::printf("%s\n", w.s.flood().c_str());
    float deepest = 0, reached = 0;
    for (int t = 1; t <= 60; ++t) {
        w.run(1);
        const float deep = w.s.lake.depth({-150, 32});
        deepest = std::max(deepest, deep);
        if (deep > 0.4f && !reached) reached = static_cast<float>(t);
        if (t % 6 == 0) std::printf("  %2d s: town %.1f m, lake %.1f, fastest %.0f, dam %d pieces of %d, town lost %d, moving %d\n", t, deep, w.s.lake.top({land::kRiver, -230}), w.s.lake.speed, w.d.sites()[static_cast<size_t>(w.city.dam())].standing, w.d.sites()[static_cast<size_t>(w.city.dam())].planned, w.lost(-400, -84, before), w.p.movingCount());
    }
    w.list(-400, -84, before);
    CHECK(reached > 3);
    CHECK(reached < 40);
    CHECK(deepest > 0.5f);                                   // it was deeper while the water could not leave the canyon
    CHECK(w.lost(-400, -84, before) > 100);
    CHECK(w.lost(-400, -84, before) < 2400);
    w.city.build();
    w.s.reset(w.city.dam());
    CHECK_FALSE(w.s.flooding());
    CHECK(w.s.lake.depth({-150, 32}) == 0);
    w.run(3);
    CHECK_FALSE(w.s.flooding());
}

TEST_CASE("the flood runs on past every border of the canyon, gets shallower and ends by itself") {
    Wild w;
    w.run(1);
    w.s.flood();
    const Flow& l = w.s.lake;
    auto most = [&](float x0, float x1, float z0, float z1) { float d = 0; for (float x = x0; x < x1; x += 3) for (float z = z0; z < z1; z += 3) d = std::max(d, l.depth({x, z})); return d; };
    float steepest = 0, sea = 0;
    for (int t = 0; t < 95; ++t) {
        w.run(1);
        sea = std::max(sea, most(-320, -90, 152, 158));
        // Never a wall of water: from one square to the next across the border the surface hardly changes, once the front has passed.
        if (t > 60) for (float z = -80; z < 115; z += 3) steepest = std::max(steepest, std::abs(l.depth({-85.5f, z}) - l.depth({-82.5f, z})));
    }
    const float inside = most(-130, -90, -60, 60), near = most(-80, -60, -60, 60), far = most(-40, -20, -60, 60), end = most(60, 154, -200, 140);
    std::printf("depth: canyon %.2f, industrial area %.2f, further on %.2f, at the end %.2f, step at the border %.2f, sea %.2f\n", inside, near, far, end, steepest, sea);
    CHECK(near > 0.12f);
    CHECK(near < inside + 0.05f);
    CHECK(far < near);
    CHECK(end < 0.09f);                                      // nothing is drawn below that
    CHECK(steepest < 0.35f);
    CHECK(sea > 0.02f);                                      // it leaves through the wall on that side
}

TEST_CASE("a recording shows the flood again, also after saving") {
    Wild w;
    Garage g(w.p, w.d);
    Disasters x(w.p, w.d, w.f);
    Recorder r;
    auto run = [&](float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { w.city.step(); w.s.step(); w.w.step(); w.p.step(); w.d.step(); w.f.step(); r.step(w.p, w.d, w.f, g, x, {}, &w.s); } };
    run(1);
    r.startTape();
    run(1);
    w.s.flood();
    run(14);
    const auto water = w.s.lake.pack();
    r.stopTape();
    REQUIRE(r.tapes().size() == 1);
    const auto clip = r.tapes()[0];
    const auto bytes = toBytes(*clip);
    const auto again = fromBytes(bytes);
    REQUIRE(again);
    std::printf("%zu ticks saved in %.2f MB\n", clip->ticks.size(), double(bytes.size()) / 1e6);
    REQUIRE(again->ticks.size() == clip->ticks.size());
    int lists = 0;
    for (size_t i = 0; i < clip->ticks.size(); ++i) {
        REQUIRE(clip->ticks[i]->sheets[0]);
        REQUIRE(again->ticks[i]->sheets[0]);
        CHECK(*clip->ticks[i]->sheets[0] == *again->ticks[i]->sheets[0]);
        lists += i && clip->ticks[i]->sheets[0] != clip->ticks[i - 1]->sheets[0];
    }
    CHECK(lists > 100);
    auto differs = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { int n = 0; for (size_t i = 0; i < a.size(); ++i) n += std::abs(int(a[i]) - int(b[i])) > 6; return n; };
    CHECK(differs(*again->ticks.back()->sheets[0], water) < 60);
    CHECK(differs(*again->ticks.front()->sheets[0], water) > 300);
}

TEST_CASE("grass grows on lawns and meadows, not on roads, floors and under water") {
    Wild w;
    const auto field = meadow(w.p.objects());
    const auto at = [&](float x, float z) { return field[static_cast<size_t>((static_cast<int>(z) + 640) * kMeadow.x + static_cast<int>(x) + 520)]; };
    CHECK(at(230, -110).y == 0);                             // the ploughed field
    CHECK(at(180, -215).y == 1);                             // the forest
    CHECK(at(166, -100).y == 0);                             // the avenue through the valley
    CHECK(at(220, -200).x < -1);                             // the brook
    CHECK(at(220, -200).y == 0);
    CHECK(at(200, 220).x < -8);                              // the harbour
    CHECK(at(20, -180).x == doctest::Approx(land::height({20.5f, -179.5f})).epsilon(0.01));
    CHECK(at(20, -180).y > 0);                               // the dry hills: the climate decides there
}

TEST_CASE("the tracks lead on foot from region to region, and the ground changes little by little") {
    Wild w;
    Player me(w.p);
    for (const auto& t : climate::tracks()) {
        const glm::vec2 from = t.points.front();
        const auto at = w.city.landing(from, 0);
        REQUIRE(at);
        me.teleport(at->at, 0, 0);
        size_t next = 1;
        float walked = 0;
        for (int i = 0; i < 60 * 90 && next < t.points.size(); ++i) {
            const glm::vec3 feet = me.feet(1);
            const glm::vec2 way = t.points[next] - glm::vec2(feet.x, feet.z);
            if (glm::length(way) < 3) { ++next; continue; }
            me.look(std::atan2(-way.x, -way.y) - me.yaw(), 0);
            MoveInput in;
            in.move = {0, 1};
            in.sprint = true;
            me.step(in);
            w.p.step();
            walked += Physics::kStep;
        }
        const glm::vec3 feet = me.feet(1);
        std::printf("  from %s to %s in %.0f s, at %.0f %.1f %.0f\n", District::regionAt({from.x, 0, from.y}), District::regionAt(feet), double(walked), double(feet.x), double(feet.y), double(feet.z));
        CHECK(next == t.points.size());
    }
    // Two metres further, neither sand nor grass changes by more than a tenth. The edge of the harbour is a wall.
    for (float x = -320; x < 730; x += 4) for (float z = -280; z < 90; z += 4) {
        const auto a = climate::at({x, z}), b = climate::at({x + 2, z}), c = climate::at({x, z + 2});
        for (const auto& o : {b, c}) {
            if (std::abs(x - 95) < 3) continue;              // hedges and houses stand between the hills and the meadows
            CHECK(std::abs(a.sand - o.sand) < 0.10f);
            CHECK(std::abs(a.grass - o.grass) < 0.15f);
        }
    }
}

// The squares of the lake, the wave and the lava end somewhere. Whatever reaches that edge would stop there like behind a sheet of glass.
TEST_CASE("no water and no lava is ever cut off at the edge of its squares") {
    struct Edge {
        const char* name;
        float most = 0;
        glm::vec2 at{0};
        void look(const Flow& f) {
            for (int j = 0; j < f.h; ++j) for (int i = 0; i < f.w; ++i) {
                if (i > 1 && i < f.w - 2 && j > 1 && j < f.h - 2) continue;
                const size_t c = f.cell(i, j);
                if (f.bed[c] <= Slides::kSea) continue;      // out at sea the drawn sea goes on
                if (f.deep[c] > most) { most = f.deep[c]; at = f.middle(i, j); }
            }
        }
        void tell() const { std::printf("  %s: at most %.3f m at the edge, at %.0f %.0f\n", name, double(most), double(at.x), double(at.y)); CHECK_MESSAGE(most < 0.09f, name); }      // nothing is drawn below that
    };
    SUBCASE("the lake and the flood") {
        Wild w;
        Edge calm{"lake"}, flood{"flood"};
        w.run(0.5f);
        calm.look(w.s.lake);
        calm.tell();
        w.s.flood();
        for (int t = 0; t < 95; ++t) { w.run(1); flood.look(w.s.lake); }
        flood.tell();
    }
    SUBCASE("the tsunami") {
        Wild w;
        Edge wave{"tsunami"};
        w.w.flows = {&w.s.lake, &w.s.bay};
        w.s.surge();
        for (float t = 0; t < Slides::kOver + 1; t += 0.5f) { w.run(0.5f); wave.look(w.s.bay); }
        wave.tell();
    }
    SUBCASE("the lava") {
        Wild w;
        Edge lava{"lava"};
        w.s.erupt();
        for (float t = 0; t < Slides::kCold; t += 1) { w.run(1); lava.look(w.s.lava); }
        lava.tell();
    }
}
