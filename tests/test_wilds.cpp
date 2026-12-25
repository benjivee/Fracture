// Frost Peak and Red Canyon: the hills, the dam, the flood and the avalanche.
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
    Wild() { city.build(); for (auto& q : city.pools()) w.add(q); w.flows = {&s.lake, &s.snow}; s.reset(city.dam()); }
    ~Wild() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { city.step(); s.step(); w.step(); p.step(); d.step(); f.step(); } }
    void list(float x0, float x1, const std::vector<int>& before) {
        for (size_t i = 0; i < d.sites().size(); ++i) if (const auto& q = d.sites()[i]; q.centre.x > x0 && q.centre.x < x1 && q.planned && before[i] != d.missing()[i]) std::printf("  %-22s lost %d of %d\n", q.name.c_str(), d.missing()[i], q.planned);
    }
    std::vector<int> standing() const { return d.missing(); }
    int lost(float x0, float x1, const std::vector<int>& before) const { int n = 0; for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].centre.x > x0 && d.sites()[i].centre.x < x1) n += d.missing()[i] - before[i]; return n; }
};
}

TEST_CASE("the wild regions stand still, and the lake and the snow stay where they are") {
    Wild w;
    int planned = 0;
    const auto before = w.standing();
    for (const auto& q : w.d.sites()) if (q.centre.x < -84 || q.centre.x > 484) planned += q.planned;
    const double water = w.s.lake.volume();
    w.run(12);
    w.list(-400, -84, before);
    w.list(470, 900, before);
    for (const auto& q : w.d.sites()) if ((q.centre.x < -84 || q.centre.x > 484) && q.worst > 0.6f) { std::printf("  %s load %.2f\n", q.name.c_str(), double(q.worst)); CHECK_MESSAGE(q.worst < 0.90f, q.name); }
    std::printf("wilds: %d parts, %d moving, lake %.0f of %.0f m3\n", planned, w.p.movingCount(), w.s.lake.volume(), water);
    CHECK(planned > 1500);
    CHECK(w.lost(-400, -84, before) == 0);
    CHECK(w.lost(470, 900, before) == 0);
    CHECK_FALSE(w.s.flooding());
    CHECK(w.s.state == Slides::Snow::Waiting);
    CHECK(w.s.lake.volume() == doctest::Approx(water).epsilon(0.01));
}

TEST_CASE("the player walks up the mountain, stands on every place, and nothing falls through a hill") {
    Wild w;
    Player me(w.p);
    for (const auto& q : w.city.places()) {
        if (q.at.x > -84 && q.at.x < 484) continue;
        const auto to = w.city.arrive(q);
        REQUIRE(to);
        me.teleport(to->at, to->yaw, to->pitch);
        for (int i = 0; i < 90; ++i) { me.step({}); w.p.step(); }
        CHECK_MESSAGE(glm::distance(me.feet(1), q.at) < 1.5f, std::string(q.name));
    }
    me.teleport({590, land::height({590, 70}) + 0.2f, 70}, -1.5708f, 0);
    MoveInput up;
    up.move = {0, 1};
    up.sprint = true;
    for (int i = 0; i < 60 * 14; ++i) { me.step(up); w.p.step(); }
    std::printf("walked up to x %.0f, height %.1f (ground %.1f)\n", me.feet(1).x, me.feet(1).y, land::height({me.feet(1).x, me.feet(1).z}));
    CHECK(me.feet(1).y > 12);
    std::vector<ObjectId> balls;
    for (int i = 0; i < 40; ++i) {
        ObjectDesc o;
        o.shape = i % 2 ? ShapeKind::Sphere : ShapeKind::Box;
        o.size = glm::vec3(0.3f + 0.05f * static_cast<float>(i % 7));
        o.mat = MaterialId::Stone;
        const float x = i % 4 ? 640.0f + 4.0f * static_cast<float>(i) : -300.0f, z = i % 4 ? -40.0f + 4.0f * static_cast<float>(i) : -200.0f + 8.0f * static_cast<float>(i);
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
    CHECK(deepest > 0.9f);
    CHECK(w.lost(-400, -84, before) > 100);
    CHECK(w.lost(-400, -84, before) < 2400);
    w.city.build();
    w.s.reset(w.city.dam());
    CHECK_FALSE(w.s.flooding());
    CHECK(w.s.lake.depth({-150, 32}) == 0);
    w.run(3);
    CHECK_FALSE(w.s.flooding());
}

TEST_CASE("a blast sets the snow off, it buries the village and can be walked on") {
    Wild w;
    const auto before = w.standing();
    w.run(1);
    w.d.explode({720, land::height({720, 30}) + 1, 30}, 5);
    for (const auto& b : w.d.takeBlasts()) w.s.bang(b.at, b.kg);
    CHECK(w.s.state == Slides::Snow::Moving);
    float deepest = 0;
    int t = 0;
    for (; t < 90 && w.s.state == Slides::Snow::Moving; ++t) {
        w.run(1);
        deepest = std::max(deepest, w.s.snow.depth({572, 32}));
        if (t % 5 == 0) std::printf("  %2d s: village %.1f m, fastest %.0f, lost %d, moving %d\n", t, w.s.snow.depth({572, 32}), w.s.snow.speed, w.lost(470, 900, before), w.p.movingCount());
    }
    w.list(470, 900, before);
    float far = 900;
    for (size_t c = 0; c < w.s.snow.deep.size(); ++c) if (w.s.snow.deep[c] > 0.5f) far = std::min(far, w.s.snow.lo.x + w.s.snow.step * static_cast<float>(c % static_cast<size_t>(w.s.snow.w)));
    std::printf("still after %d s, deepest %.1f, reached x %.0f\n", t, deepest, far);
    CHECK(w.s.state == Slides::Snow::Lying);
    CHECK(deepest > 1);
    CHECK(far < 560);
    CHECK(w.lost(470, 900, before) > 60);
    Player me(w.p);
    const float top = w.s.snow.top({572, 32});
    me.teleport({572, top + 1, 32}, 0, 0);
    for (int i = 0; i < 120; ++i) { me.step({}); w.p.step(); }
    CHECK(me.feet(1).y > top - 0.8f);
}

TEST_CASE("a recording shows the flood and the avalanche again, also after saving") {
    Wild w;
    Garage g(w.p, w.d);
    Disasters x(w.p, w.d, w.f);
    Recorder r;
    auto run = [&](float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { w.city.step(); w.s.step(); w.w.step(); w.p.step(); w.d.step(); w.f.step(); r.step(w.p, w.d, w.f, g, x, {}, &w.s); } };
    run(1);
    r.startTape();
    run(1);
    w.s.flood();
    w.s.avalanche();
    run(14);
    const auto water = w.s.lake.pack(), snow = w.s.snow.pack();
    r.stopTape();
    REQUIRE(r.tapes().size() == 1);
    const auto clip = r.tapes()[0];
    const auto bytes = toBytes(*clip);
    const auto again = fromBytes(bytes);
    REQUIRE(again);
    std::printf("%zu ticks saved in %.2f MB\n", clip->ticks.size(), double(bytes.size()) / 1e6);
    REQUIRE(again->ticks.size() == clip->ticks.size());
    int lists = 0;
    for (size_t i = 0; i < clip->ticks.size(); ++i) for (int k = 0; k < 2; ++k) {
        REQUIRE(clip->ticks[i]->sheets[k]);
        REQUIRE(again->ticks[i]->sheets[k]);
        CHECK(*clip->ticks[i]->sheets[k] == *again->ticks[i]->sheets[k]);
        lists += i && clip->ticks[i]->sheets[k] != clip->ticks[i - 1]->sheets[k];
    }
    CHECK(lists > 200);
    auto differs = [](const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) { int n = 0; for (size_t i = 0; i < a.size(); ++i) n += std::abs(int(a[i]) - int(b[i])) > 6; return n; };
    CHECK(differs(*again->ticks.back()->sheets[0], water) < 60);
    CHECK(differs(*again->ticks.back()->sheets[1], snow) < 60);
    CHECK(differs(*again->ticks.front()->sheets[0], water) > 300);
}

TEST_CASE("the ski lift runs until a mast breaks, and takes people up") {
    Wild w;
    ObjectId button = kNoObject, arm = kNoObject;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) {
        const Object& o = w.p.objects()[i];
        if (!o.alive) continue;
        if (const char* h = w.city.hint(i); h && std::string_view(h).find("up the mountain") != std::string_view::npos) button = i;
        if (std::string_view(o.desc.name) == "Lift arm") arm = i;
    }
    REQUIRE(button != kNoObject);
    CHECK(w.city.use(button) == "The top of Frost Peak");
    const auto to = w.city.takeRide();
    REQUIRE(to);
    CHECK(to->y > 70);
    w.run(1);
    if (arm != kNoObject) { w.d.explode(w.p.get(arm)->curr.pos, 4); w.run(3); }
    int cabins = 0;
    for (const auto& o : w.p.objects()) cabins += o.alive && std::string_view(o.desc.name) == "Lift cabin";
    CHECK(cabins == 12);
    CHECK(w.city.use(button) == "The lift is broken");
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
    // Two metres further, neither sand nor snow nor grass changes by more than a tenth. The edge of the harbour is a wall.
    for (float x = -320; x < 640; x += 4) for (float z = -280; z < 90; z += 4) {
        const auto a = climate::at({x, z}), b = climate::at({x + 2, z}), c = climate::at({x, z + 2});
        for (const auto& o : {b, c}) {
            if (std::abs(x - 95) < 3) continue;              // hedges and houses stand between the hills and the meadows
            CHECK(std::abs(a.sand - o.sand) < 0.10f);
            CHECK(std::abs(a.snow - o.snow) < 0.10f);
            CHECK(std::abs(a.grass - o.grass) < 0.15f);
        }
    }
}
