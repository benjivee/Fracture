// Craters: they stay, things and people go into them, and the ground around and under buildings holds.
#include "game/digging.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/meadow.h"
#include "game/recorder.h"
#include "physics/land.h"
#include "player/player.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Pit {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Digging g{p, d};
    float slowest = 0;
    Pit() { k.build(); g.reset(k.pools()); }
    ~Pit() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) step(); }
    void step() { k.step(); p.step(); d.step(); blasts(); }
    void blasts() { for (const auto& b : d.takeBlasts()) g.blast(b.at, b.kg); }
    void boom(glm::vec3 at, float kg) {
        const auto t = std::chrono::steady_clock::now();
        d.explode(at, kg);
        blasts();
        slowest = std::max(slowest, std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t).count());
    }
    float floor(glm::vec2 q) const { const auto h = p.raycast({q.x, g.pits().height(q) + 3, q.y}, {0, -1, 0}, 40); return h ? h->point.y : -99; }
};
}

TEST_CASE("explosions dig craters in every region, and bigger ones dig bigger craters") {
    Pit b;
    b.run(0.5f);
    struct Spot { const char* name; glm::vec2 at; };
    for (const Spot& s : {Spot{"street", {140, 32}}, {"East City", {600, 32}}, {"valley", {210, -240}}, {"harbour", {240, 102}}, {"runway", {600, -232}}, {"base", {-90, -472}}, {"yard", {10, 34}},
                          {"desert town", {-140, 30}}, {"Dust Hills", {-20, -200}}, {"dunes", {20, 130}}, {"rocks", {-110, -120}}}) {
        CAPTURE(s.name);
        const float before = b.floor(s.at), base = b.g.ground().height(s.at);
        CHECK(std::abs(before - base) < 0.08f);
        b.boom({s.at.x, base + 0.3f, s.at.y}, 8);
        const float after = b.floor(s.at), aim = b.g.pits().height(s.at);
        std::printf("  %-12s ground %6.2f, then %6.2f, says %6.2f\n", s.name, static_cast<double>(before), static_cast<double>(after), static_cast<double>(aim));
        CHECK(after < before - 0.6f);
        CHECK(std::abs(after - aim) < 0.12f);
        for (float r : {4.4f, 6.0f, 9.0f}) for (int k = 0; k < 8; ++k) {                       // no gap around it
            const glm::vec2 q = s.at + r * glm::vec2(std::cos(0.785f * static_cast<float>(k)), std::sin(0.785f * static_cast<float>(k)));
            const float y = b.floor(q);
            CHECK(y > b.g.ground().height(q) - 2.2f);
        }
    }
    b.boom({140, 0.3f, -10}, 1.5f);
    const float small = -b.g.pits().delta({140, -10});
    b.boom({600, 0.3f, 60}, 40);
    const float large = -b.g.pits().delta({600, 60});
    std::printf("  1.5 kg: %.2f m deep, 40 kg: %.2f m, slowest %.0f ms\n", static_cast<double>(small), static_cast<double>(large), static_cast<double>(b.slowest));
    CHECK(large > small * 2);
    const float once = b.floor({140, 32});
    b.boom({140, once + 0.3f, 32}, 8);
    CHECK(b.floor({140, 32}) < once - 0.2f);                 // deeper the second time
}

TEST_CASE("nothing is dug under buildings, under water or from high up") {
    Pit b;
    CHECK(!b.g.blast({166, 14, 32}, 8));
    CHECK(!b.g.blast({200, -8.5f, 230}, 8));                 // the sea
    CHECK(!b.g.blast({land::kRiver, -2, 60}, 8));
    const int s = [&] { for (size_t i = 0; i < b.d.sites().size(); ++i) if (b.d.sites()[i].name == "Expanse tower") return static_cast<int>(i); return -1; }();
    REQUIRE(s >= 0);
    const auto& site = b.d.sites()[static_cast<size_t>(s)];
    CHECK(!b.g.blast({site.centre.x, 0.3f, site.centre.z}, 8));
    for (int i = 0; i < 6; ++i) b.g.blast({site.lo.x - 1 + 5 * static_cast<float>(i), 0.3f, site.lo.y - 3}, 8);
    CHECK(b.g.pits().holes().size() >= 5);
    b.run(4);
    CHECK(b.d.missing(s) == 0);                              // holes next to it leave it standing
}

TEST_CASE("people and cars get into a crater and out of it, and things roll in") {
    Pit b;
    b.boom({140, 0.3f, 32}, 8);
    b.run(3);
    Player me(b.p);
    me.teleport({134, 0.3f, 32}, -1.5708f, 0);
    float low = 9;
    for (int i = 0; i < 60 * 8 && me.feet(1).x < 146; ++i) { MoveInput m; m.move = {0, 1}; me.step(m); b.step(); low = std::min(low, me.feet(1).y); }
    std::printf("  walked down to %.2f, came out at x %.1f\n", static_cast<double>(low), static_cast<double>(me.feet(1).x));
    CHECK(low < -0.6f);
    CHECK(me.feet(1).x >= 146);
    CHECK(me.feet(1).y > -0.3f);
    me.teleport({140, 0.3f, 20}, 0, 0);
    Garage g{b.p, b.d};
    REQUIRE(g.spawn(VehicleKind::RamTruck, {120, 0.02f, 32}, 0));
    const ObjectId frame = g.vehicles().back().frame;
    for (int i = 0; i < 60; ++i) { g.step(); b.step(); }
    REQUIRE(g.enter(frame));
    for (int i = 0; i < 60 * 9 && b.p.objects()[frame].curr.pos.x < 152; ++i) { g.input = {1, 0, false, false}; g.step(); b.step(); }
    std::printf("  truck at x %.1f, y %.2f, health %.2f\n", static_cast<double>(b.p.objects()[frame].curr.pos.x), static_cast<double>(b.p.objects()[frame].curr.pos.y), static_cast<double>(g.driven() ? g.health(*g.driven()) : -1));
    CHECK(b.p.objects()[frame].curr.pos.x >= 152);
    ObjectDesc ball;
    ball.shape = ShapeKind::Sphere;
    ball.size = glm::vec3(0.5f);
    ball.mat = MaterialId::Rubber;
    ball.at.pos = {141.4f, 0.8f, 32.6f};
    const ObjectId id = b.p.add(ball, true);
    b.run(8);
    CHECK(b.p.objects()[id].alive);
    CHECK(b.p.objects()[id].curr.pos.y < -0.5f);
}

TEST_CASE("a lamp whose footing is dug away falls over") {
    Pit b;
    b.run(0.5f);
    ObjectId lamp = kNoObject;
    for (ObjectId i = 0; i < b.p.objects().size(); ++i) if (const Object& o = b.p.objects()[i]; o.alive && !o.desc.dynamic && std::string_view(o.desc.name) == "Lamp post" && o.curr.pos.x > 110 && o.curr.pos.x < 330) { lamp = i; break; }
    if (lamp == kNoObject) for (ObjectId i = 0; i < b.p.objects().size(); ++i) if (const Object& o = b.p.objects()[i]; o.alive && o.desc.structural && !o.desc.dynamic && o.desc.size.y > 4 && o.desc.size.x < 0.4f && o.curr.pos.x > 110 && o.curr.pos.x < 330 && o.curr.pos.y < 4) { lamp = i; break; }
    REQUIRE(lamp != kNoObject);
    const glm::vec3 at = b.p.objects()[lamp].curr.pos;
    std::printf("  %s at %.0f %.0f\n", b.p.objects()[lamp].desc.name, static_cast<double>(at.x), static_cast<double>(at.z));
    REQUIRE(b.g.hole({at.x + 0.4f, at.z}, 3, 1.3f));
    b.run(5);
    const Object* o = b.p.get(lamp);
    // It lies there, or leans on the edge of the hole, well out of the upright.
    const float upright = o ? (o->curr.rot * glm::vec3(0, 1, 0)).y : 0;
    std::printf("  upright %.2f, %.2f m lower\n", static_cast<double>(upright), static_cast<double>(o ? at.y - o->curr.pos.y : 0));
    CHECK((!o || (upright < 0.9f && o->curr.pos.y < at.y - 0.4f)));
}

TEST_CASE("many craters stay cheap, and recordings know them") {
    Pit b;
    const auto t = std::chrono::steady_clock::now();
    int dug = 0;
    for (int i = 0; i < 80; ++i) dug += b.g.hole({130 + 2.5f * static_cast<float>(i), i % 2 ? 30.0f : 34.0f}, 2.5f, 1.0f).has_value();
    std::printf("  %d holes in %.0f ms\n", dug, static_cast<double>(std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t).count()));
    CHECK(dug == 80);
    const auto h = holesIn(b.p.objects());
    REQUIRE(h.size() == 80);
    CHECK(glm::distance(h[3].at, b.g.pits().holes()[3].at) < 0.01f);
    CHECK(std::abs(h[3].depth - 1) < 0.01f);
    CHECK(b.g.hole({640, -190}, 20, 8));
    b.run(2);
}
