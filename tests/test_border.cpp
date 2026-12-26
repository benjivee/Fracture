// The world has no walls that hold, and no visible end.
#include "game/district.h"
#include "game/water.h"
#include "physics/land.h"
#include "player/player.h"
#include <cstdio>
#include <doctest.h>
#include <map>
#include <set>

using namespace fr;

namespace {
struct World {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Water w{p, f};
    World() { city.build(); for (auto& q : city.pools()) w.add(q); }
    ~World() { d.clear(); }
    void run(int steps) { for (int i = 0; i < steps; ++i) { city.step(); p.step(); d.step(); } }
    int count(const char* name) const { int n = 0; for (const Object& o : p.objects()) n += o.alive && o.desc.structural && o.desc.name == std::string_view(name); return n; }
    int standing(const char* name) const { int n = 0; for (ObjectId i = 0; i < p.objects().size(); ++i) n += p.objects()[i].alive && p.objects()[i].desc.name == std::string_view(name) && d.isStanding(i); return n; }
};
}

TEST_CASE("everything that sticks out of the ground can be broken") {
    World w;
    // The machines hang from something that breaks. The rest is land: quays, the slipway, and the concrete below the dam and the lighthouse.
    const std::set<std::string> moves{"Crane trolley", "Warehouse door"}, land{"Mole", "Slipway", "Dam foot", "Foundation", "Breakwater", "Quay wall", "Rock"};
    std::map<std::string, int> found;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) {
        const Object& o = w.p.objects()[i];
        if (!o.alive || o.desc.shape == ShapeKind::Land || o.desc.dynamic || (o.desc.structural && !w.d.foundation(i)) || land::cave(o.curr.pos)) continue;
        const glm::mat3 m = glm::mat3_cast(o.curr.rot);
        float top = o.curr.pos.y;
        for (int k = 0; k < 3; ++k) top += std::abs(m[k].y) * o.desc.size[k] * 0.5f;
        if (top < land::height({o.curr.pos.x, o.curr.pos.z}) + 0.2f || moves.count(o.desc.name)) continue;
        if (land.count(o.desc.name)) { CHECK_MESSAGE((top < 1.0f || std::string(o.desc.name) == "Dam foot" || std::string(o.desc.name) == "Rock"), std::string(o.desc.name)); continue; }
        ++found[o.desc.name];
    }
    for (const auto& [name, n] : found) std::printf("  cannot be broken: %d x %s\n", n, name.c_str());
    CHECK(found.empty());
}

TEST_CASE("walls, hedges, fences, bushes, rocks and halls stand by themselves and break") {
    World w;
    w.run(180);
    for (const std::string site : {"Rolling mill", "Machine works", "Assembly hall", "Cable works", "Boiler works", "Tall chimney"}) {
        bool there = false;
        for (const auto& q : w.d.sites()) if (q.name == site) { there = true; CHECK_MESSAGE(q.standing > 15, site); CHECK_MESSAGE(q.worst < 1.0f, site); }
        CHECK_MESSAGE(there, site);
    }
    std::vector<std::string> kinds{"District wall", "Base wall", "City wall", "Harbour wall", "Hedge", "Airport fence", "Railing", "Bush", "Boulder", "Rock gate", "Chimney ring", "Gate post", "Conveyor", "Bollard"};
    for (const std::string& name : kinds) {
        const int planned = w.count(name.c_str()), now = w.standing(name.c_str());
        CHECK_MESSAGE(planned > 0, name);
        CHECK_MESSAGE(now == planned, name << ": " << now << " of " << planned);
        ObjectId some = kNoObject;
        for (ObjectId i = 0; i < w.p.objects().size() && some == kNoObject; ++i) if (w.p.objects()[i].alive && w.p.objects()[i].desc.name == name && w.d.isStanding(i)) some = i;
        REQUIRE(some != kNoObject);
        w.d.explode(w.p.get(some)->curr.pos + glm::vec3(0.6f, 0.5f, 0.6f), 6);
        w.run(30);
        CHECK_MESSAGE(w.standing(name.c_str()) < now, name);
    }
}

TEST_CASE("a wall falls when its lower half is gone, and the ball of the crane when its beam is") {
    World w;
    // The upper row of one stretch hangs on what is beside it at first, but nothing floats once a whole stretch has lost its feet.
    std::vector<ObjectId> low;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) { const Object& o = w.p.objects()[i]; if (o.alive && o.desc.name == std::string_view("Base wall") && o.curr.pos.y < 1.0f) low.push_back(i); }
    REQUIRE(low.size() > 20);
    for (ObjectId i : low) w.d.erase(i);
    w.run(240);
    int floating = 0;
    for (const Object& o : w.p.objects()) floating += o.alive && o.desc.name == std::string_view("Base wall") && o.curr.pos.y > 1.6f;
    CHECK(floating < 8);

    ObjectId ball = kNoObject;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (const Object& o = w.p.objects()[i]; o.alive && o.desc.name == std::string_view("Wrecking ball") && o.desc.size.x > 1) ball = i;
    REQUIRE(ball != kNoObject);
    const float hangs = w.p.get(ball)->curr.pos.y;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (const Object& o = w.p.objects()[i]; o.alive && o.desc.name == std::string_view("Crane") && w.d.isStanding(i)) w.d.erase(i);
    w.run(180);
    CHECK(w.p.get(ball)->curr.pos.y < hangs - 0.5f);
}

TEST_CASE("the land goes on past the edge of the map, without steps, and everybody turns round out there") {
    // Along the whole edge the ground goes on at the height it has inside.
    int steps = 0, points = 0;
    auto edge = [&](glm::vec2 in, glm::vec2 out) { ++points; steps += std::abs(land::height(in) - land::height(out)) > 1.2f; };
    for (float z = -499; z < 120; z += 1) { edge({-323.9f, z}, {-324.1f, z}); const float x = z < -290 ? 480.0f : 736.0f; edge({x - 0.1f, z}, {x + 0.1f, z}); }
    for (float x = -323; x < 735; x += 1) { const float z = x < 480 ? -500.0f : -290.0f; edge({x, z + 0.1f}, {x, z - 0.1f}); }
    std::printf("steps at the edge: %d of %d metres\n", steps, points);
    CHECK(steps < points / 40);
    CHECK(land::beyond({0, 0}) == 0);
    CHECK(land::beyond({600, -400}) == doctest::Approx(110));
    CHECK(land::homeward({-380, 0}) == glm::vec2(0));

    World w;
    Player me(w.p);
    MoveInput in;
    in.move = {0, 1};
    in.sprint = true;
    const struct { glm::vec3 at; float yaw; std::string where; } ways[] = {{{-322, 0, -470}, 1.5708f, "west"}, {{-100, 0, -496}, 0, "north"}, {{300, 0, -480}, 0, "woods"}, {{600, 0, -293}, 0, "behind the airport"},
                                                                           {{730, 0, 0}, -1.5708f, "east"}, {{560, 0, 160}, 3.1416f, "sea"}, {{0, 0, 200}, 3.1416f, "beach"}, {{-204, 0, 170}, 3.1416f, "canyon"}};
    for (const auto& q : ways) {
        const float ground = land::height({q.at.x, q.at.z});
        me.teleport({q.at.x, std::max(ground, -1.5f) + 0.3f, q.at.z}, q.yaw);
        float most = 0, last = 0;
        for (int i = 0; i < 60 * 60; ++i) {
            me.water = w.w.level(me.feet(1));
            me.step(in);
            w.p.step();
            const glm::vec3 at = me.feet(1);
            last = land::beyond({at.x, at.z});
            most = std::max(most, last);
            REQUIRE_MESSAGE(at.y > (at.z > 130 ? -10.0f : land::height({at.x, at.z}) - 1.0f), q.where);
        }
        std::printf("  %-20s got %.0f m out, stays at %.0f m\n", q.where.c_str(), most, last);
        CHECK_MESSAGE(most > 60, q.where);
        CHECK_MESSAGE(most < 135, q.where);
    }
}
