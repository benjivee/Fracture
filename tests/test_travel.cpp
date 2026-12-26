// Going to places by map.
#include "game/district.h"
#include "player/player.h"
#include <cstdio>
#include <doctest.h>

using namespace fr;

namespace {
struct Town {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Town() { city.build(); }
    ~Town() { d.clear(); }
    // True when someone can stand there for a second.
    bool stands(Player& me, const District::Place& at) {
        me.teleport(at.at, at.yaw, at.pitch);
        for (int i = 0; i < 60; ++i) { me.step({}); p.step(); d.step(); me.update(Physics::kStep); }
        const glm::vec3 now = me.feet(1);
        if (glm::distance(now, at.at) < 1.0f && me.onGround()) return true;
        std::printf("%s: %.1f %.1f %.1f, stands at %.1f %.1f %.1f\n", at.name, at.at.x, at.at.y, at.at.z, now.x, now.y, now.z);
        return false;
    }
};
} // namespace

TEST_CASE("every place on the map can be stood on") {
    Town t;
    Player me(t.p);
    CHECK(t.city.places().size() > 40);
    for (const auto& p : t.city.places()) {
        CAPTURE(std::string(p.name));
        const auto to = t.city.arrive(p);
        REQUIRE(to);
        if (std::string_view(p.name) == "Runway") CHECK(std::string_view(District::regionAt(to->at)) == "Airport");           // the one people look for
        if (std::string_view(p.name) == "Base runway") CHECK(std::string_view(District::regionAt(to->at)) == "Military Base");
        CHECK(glm::distance(to->at, p.at) < 0.01f);          // nothing in the way
        CHECK(t.stands(me, *to));
    }
}

TEST_CASE("a click anywhere on the map leads to free ground close by") {
    Town t;
    Player me(t.p);
    int tried = 0;
    for (const auto& a : District::areas()) for (float x = a.lo.x + 7; x < a.hi.x; x += 31) for (float z = a.lo.y + 9; z < a.hi.y; z += 27) {
        const auto to = t.city.landing({x, z});
        CAPTURE(x); CAPTURE(z);
        REQUIRE(to);
        CHECK(glm::distance(glm::vec2(to->at.x, to->at.z), {x, z}) < 130);
        CHECK(std::string_view(District::regionAt(to->at)).size() > 0);
        if (++tried % 4 == 0) CHECK(t.stands(me, *to));
    }
    // A building: beside it, looking at it.
    for (const auto& s : t.d.sites()) if (s.planned && !s.small) {
        CAPTURE(s.name);
        const glm::vec2 mid = (s.lo + s.hi) * 0.5f;
        const auto to = t.city.landing(mid);
        REQUIRE(to);
        const glm::vec2 way = mid - glm::vec2(to->at.x, to->at.z);
        if (glm::length(way) > 3) CHECK(glm::dot(glm::normalize(way), glm::vec2(-std::sin(to->yaw), -std::cos(to->yaw))) > 0.99f);
    }
    // Outside the world there is nothing, so it is the nearest edge or no landing at all.
    if (const auto out = t.city.landing({-40, -280})) CHECK(out->at.y > -1);
}

TEST_CASE("a room that has fallen is left out, and the ground beside it taken") {
    Town t;
    Player me(t.p);
    const District::Place* office = nullptr;
    for (const auto& p : t.city.places()) if (std::string_view(p.name) == "Tower office") office = &p;
    REQUIRE(office);
    CHECK(office->indoors);
    CHECK(t.city.arrive(*office)->at.y > 60);
    const District::Place nowhere{"Tower office", {312, 90, 39}, 0, 0, true};        // the air above the street
    const auto to = t.city.arrive(nowhere);
    REQUIRE(to);
    CHECK(to->at.y < 2);
    CHECK(t.stands(me, *to));
}
