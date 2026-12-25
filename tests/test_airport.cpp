// The airport: it stands, the terminal can be walked through, the airliners fly and land, and all of it can be wrecked.
#include "game/district.h"
#include "game/garage.h"
#include "game/military.h"
#include "player/player.h"
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Port {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Garage g{p, d};
    Port() { k.build(); }
    ~Port() { d.clear(); }
    void run(float seconds, DriveInput in = {}) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { g.input = in; in.swing = false; g.step(); k.step(); p.step(); d.step(); } }
    int site(std::string_view n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
    glm::vec3 at() const { return p.objects()[g.driven()->frame].curr.pos; }
};
glm::vec3 to(float yaw, float up) { return glm::normalize(glm::vec3(std::cos(yaw), up, -std::sin(yaw))); }
}

TEST_CASE("the airport stands, and its planes wait on the apron") {
    Port b;
    parkPlanes(b.g);
    CHECK(b.g.vehicles().size() == 5);
    b.run(6);
    for (const char* n : {"Airport terminal", "Airport tower", "Airport hangar", "Repair hangar", "Fire house", "Waiting room", "Boarding steps"}) {
        const int s = b.site(n);
        CAPTURE(n);
        REQUIRE(s >= 0);
        CHECK(b.d.missing(s) == 0);
        std::printf("  %-17s %4d parts, load %.2f\n", n, b.d.sites()[size_t(s)].planned, static_cast<double>(b.d.sites()[size_t(s)].worst));
        CHECK(b.d.sites()[size_t(s)].worst < 0.95f);
    }
    for (const auto& v : b.g.vehicles()) { CAPTURE(v.model->name); CHECK(b.g.health(v) == 1); CHECK(b.p.bodyMembers(v.frame).size() == v.model->pieces.size()); }
    std::printf("  airliner %.0f kg, %d moving\n", static_cast<double>(b.p.bodyMass(b.g.vehicles()[0].frame)), b.p.movingCount());
    CHECK(b.p.movingCount() < 20);
}

TEST_CASE("the way to the planes leads from the valley through the terminal") {
    Port b;
    Player me(b.p);
    auto walk = [&](glm::vec2 from, glm::vec2 to_) {
        const glm::vec2 way = glm::normalize(to_ - from);
        me.teleport({from.x, 0.2f, from.y}, std::atan2(-way.x, -way.y), 0);
        for (int i = 0; i < 60 * 40; ++i) {
            MoveInput m;
            m.move = {0, 1};
            m.sprint = true;
            me.step(m); b.k.step(); b.p.step(); b.d.step();
            if (glm::dot(glm::vec2(me.feet(1).x, me.feet(1).z) - to_, way) > 0) return true;
        }
        std::printf("  stuck at %.1f %.1f\n", static_cast<double>(me.feet(1).x), static_cast<double>(me.feet(1).z));
        return false;
    };
    CHECK(walk({166, -280}, {166, -302}));
    CHECK(walk({197.5f, -300}, {197.5f, -356}));                // in at one side, out at the other
    CHECK(walk({246.5f, -300}, {246.5f, -326}));
}

TEST_CASE("an airliner takes off, flies and lands again") {
    Port b;
    REQUIRE(b.g.spawn(VehicleKind::Airliner, {126, 0.02f, -442}, 0));
    b.run(1);
    REQUIRE(b.g.enter(b.g.vehicles().back().frame));
    for (int i = 0; i < 50 && b.g.driven()->cruise <= 0; ++i) b.run(0.25f, {1, 0, false, false, to(0, 0.12f)});
    REQUIRE(b.g.driven()->cruise > 0);
    std::printf("  %.0f m of runway\n", static_cast<double>(b.at().x - 126));
    CHECK(b.at().x - 126 < 170);
    b.run(1.0f, {-1, 0, false, false, to(0, 0.12f)});
    const float top = b.g.height(*b.g.driven());
    CHECK(top > 2);
    float t = 0;
    while (b.g.driven() && b.g.driven()->cruise > 0 && t < 12) { b.run(0.25f, {-1, 0, false, false, to(0, -0.12f)}); t += 0.25f; }
    REQUIRE(b.g.driven());
    CHECK(b.g.driven()->cruise <= 0);
    b.run(5, {-1, 0, false, false, to(0, -0.12f)});
    std::printf("  down from %.0f m after %.1f s, stands at x %.0f, condition %.2f\n", static_cast<double>(top), static_cast<double>(t), static_cast<double>(b.at().x), static_cast<double>(b.g.health(*b.g.driven())));
    CHECK(b.g.health(*b.g.driven()) > 0.8f);
}

TEST_CASE("the terminal comes down when its columns are blown away") {
    Port b;
    b.run(1);
    const int s = b.site("Airport terminal");
    for (float x : {187.0f, 208.0f, 229.0f, 250.0f}) { b.d.explode({x, 1.2f, -332}, 12); b.run(0.3f); }
    b.run(8);
    std::printf("  %d of %d gone\n", b.d.missing(s), b.d.sites()[size_t(s)].planned);
    CHECK(b.d.missing(s) * 3 > b.d.sites()[size_t(s)].planned);
}
