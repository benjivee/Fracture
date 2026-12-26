// Fire Mountain: the lava leaves the crater, reaches Cinder Village, burns and buries what is there, and becomes rock that carries things.
#include "game/disasters.h"
#include "game/district.h"
#include "game/film.h"
#include "game/slides.h"
#include "game/water.h"
#include <cstdio>
#include <doctest.h>

using namespace fr;

namespace {
struct Fires {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Water w{p, f};
    Slides s{p, d};
    Disasters x{p, d, f};
    Fires() { s.fire = &f; s.sky = &x; city.build(); for (auto& q : city.pools()) w.add(q); w.flows = {&s.lake, &s.bay}; s.reset(city.dam()); }
    ~Fires() { d.clear(); }
    void step() { city.step(); x.step(); s.step(); w.step(); p.step(); d.step(); f.step(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60 + 0.5f); ++i) step(); }
};
const glm::vec3 kGully{240, 0, -398}, kStreet{374, 0.2f, -398}, kAway{444, 0.2f, -398};
glm::vec3 on(glm::vec3 p) { p.y = land::height({p.x, p.z}) + 0.2f; return p; }
}

TEST_CASE("lava runs down from Fire Mountain, burns and buries the village, and becomes rock") {
    Fires b;
    for (const DrawItem& o : b.city.paint()) if (o.mesh == MeshId::Sphere && o.size.x > 50) {      // the hills on the horizon stay there
        const bool inside = std::abs(o.pos.x - 388) < 68 + o.size.x * 0.5f && std::abs(o.pos.z + 400) < 95 + o.size.z * 0.5f;
        CHECK_FALSE(inside);
    }
    const auto before = b.d.missing();
    b.run(0.5f);
    CHECK_FALSE(b.s.erupting());
    CHECK(b.s.rockAt({kStreet.x, kStreet.z}) == 0);
    CHECK(b.s.glowing({360, 0, -398}));                        // the lake in the crater always glows
    std::printf("%s\n", b.s.erupt().c_str());
    CHECK(b.s.erupt() == "Fire Mountain is erupting already");
    b.run(4);
    CHECK(b.x.meteors().empty());                            // first it only trembles
    CHECK(b.s.shaking({360, 0, -398}) > 0.1f);
    CHECK(b.s.shaking({200, 0, 200}) == 0);
    float gully = 0, street = 0, away = 0, hottest = 0;
    size_t rocks = 0;
    int burning = 0;
    for (float t = 4.5f; t < Slides::kCold + 1.5f; t += 0.5f) {
        b.run(0.5f);
        if (b.s.hot(on(kGully)) > 0 && gully == 0) gully = t;
        if (const float h = b.s.hot(on(kStreet)); h > 0) { if (street == 0) street = t; hottest = std::max(hottest, h); }
        away = std::max(away, b.s.rockAt({kAway.x, kAway.z}));
        rocks = std::max(rocks, b.x.meteors().size());
        burning = std::max(burning, b.f.burning());
    }
    const auto after = b.d.missing();
    int village = 0, far = 0;
    for (size_t i = 0; i < after.size(); ++i) {
        const glm::vec3 c = b.d.sites()[i].centre;
        if (c.x > 30 && c.x < 480 && c.z < -290) village += after[i] - before[i];
        if (c.z > -200) far += after[i] - before[i];
    }
    const float deep = b.s.rockAt({kStreet.x, kStreet.z});
    std::printf("  gully after %.1f s, village after %.1f s, %.1f m of rock there, heat %.2f; %zu rocks in the air, %d burning; lost %d in the village, %d far away\n", double(gully), double(street), double(deep), double(hottest), rocks, burning, village, far);
    CHECK(gully > Slides::kBlast);
    CHECK(gully < 30);
    CHECK(street > gully + 15);                              // time to watch it come, and to leave
    CHECK(street < Slides::kPours + 25);
    CHECK(hottest > 0.4f);
    CHECK(deep > 1);
    CHECK(away < 0.3f);                                      // it ends inside the village
    CHECK(rocks >= 8);
    CHECK(burning > 20);
    CHECK(village > 250);
    CHECK(far < 20);
    CHECK_FALSE(b.s.erupting());
    CHECK(b.s.hot(on(kStreet)) == 0);

    // The rock carries what is put on it.
    ObjectDesc ball;
    ball.shape = ShapeKind::Sphere;
    ball.size = glm::vec3(0.6f);
    ball.mat = MaterialId::Steel;
    ball.dynamic = true;
    ball.at.pos = {300, land::height({300, -398}) + b.s.rockAt({300, -398}) + 1.5f, -398};
    const ObjectId id = b.p.add(ball);
    b.run(1.5f);
    REQUIRE(b.p.get(id));
    const glm::vec3 lies = b.p.get(id)->curr.pos;
    CHECK(lies.y > land::height({lies.x, lies.z}) + b.s.rockAt({lies.x, lies.z}) - 0.5f);

    // The next one runs over it, and can be told to stop. A rebuild takes all of it away.
    b.s.erupt();
    CHECK(b.s.rockAt({kStreet.x, kStreet.z}) == doctest::Approx(deep));
    b.run(20);
    b.s.quiet();
    CHECK(b.s.eruptAge() >= Slides::kPours);
    const double volume = b.s.lava.volume();
    b.run(3);
    CHECK(b.s.lava.volume() < volume + 1);
    CHECK(b.s.rockAt({300, -398}) > 1);
    b.s.reset(b.city.dam());
    CHECK_FALSE(b.s.erupting());
    CHECK(b.s.rockAt({300, -398}) == 0);
    CHECK(b.s.packLava() == b.s.asleep);
}

TEST_CASE("a recording shows the lava again, also after saving") {
    Fires b;
    Garage g(b.p, b.d);
    Recorder r;
    auto run = [&](float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { b.step(); r.step(b.p, b.d, b.f, g, b.x, {}, &b.s); } };
    run(0.5f);
    r.startTape();
    run(0.5f);
    b.s.erupt();
    run(22);
    const auto lava = b.s.packLava();
    r.stopTape();
    REQUIRE(r.tapes().size() == 1);
    const auto clip = r.tapes()[0];
    const auto bytes = toBytes(*clip);
    const auto again = fromBytes(bytes);
    REQUIRE(again);
    REQUIRE(again->ticks.size() == clip->ticks.size());
    std::printf("  %zu ticks saved in %.2f MB\n", clip->ticks.size(), double(bytes.size()) / 1e6);
    int bad = 0;
    for (size_t i = 0; i < clip->ticks.size(); ++i) { REQUIRE(again->ticks[i]->sheets[2]); bad += *clip->ticks[i]->sheets[2] != *again->ticks[i]->sheets[2]; }
    CHECK(bad == 0);
    CHECK(*again->ticks.front()->sheets[2] == b.s.asleep);
    const auto& last = *again->ticks.back()->sheets[2];
    REQUIRE(last.size() == lava.size());
    CHECK(std::abs(int(last.back()) - int(lava.back())) <= 1);
    int differs = 0;
    for (size_t i = 0; i < lava.size(); ++i) differs += std::abs(int(last[i]) - int(lava[i])) > 12;
    CHECK(differs < 300);
}
