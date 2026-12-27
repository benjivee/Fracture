// Harbor Bay and Green Valley: water, ships, boats, mill and bell.
#include "game/district.h"
#include "game/garage.h"
#include "player/player.h"
#include <cstdio>
#include <doctest.h>

using namespace fr;

namespace {
struct Land {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Water w{p, f};
    Garage g{p, d};
    Land() { city.build(); for (auto& q : city.pools()) w.add(q); g.water = &w; }
    ~Land() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { g.step(); city.step(); w.step(); p.step(); d.step(); f.step(); } }
    int site(std::string_view name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
    ObjectId find(std::string_view name, glm::vec3 near) const {
        ObjectId best = kNoObject;
        float far = 1e9f;
        for (ObjectId i = 0; i < p.objects().size(); ++i) if (const Object& o = p.objects()[i]; o.alive && name == o.desc.name && glm::distance(o.curr.pos, near) < far) { best = i; far = glm::distance(o.curr.pos, near); }
        return best;
    }
};
}

TEST_CASE("both regions stand still, and nothing in them is overloaded") {
    Land s;
    std::vector<int> before;
    for (const auto& q : s.d.sites()) before.push_back(q.standing);
    s.run(12);
    int total = 0;
    for (size_t i = 0; i < s.d.sites().size(); ++i) {
        const auto& q = s.d.sites()[i];
        if (q.centre.z <= District::kCityHi.y && q.centre.z >= District::kCityLo.y) continue;
        total += q.planned;
        if (!q.small) std::printf("  %-18s %4d parts, load %.2f\n", q.name.c_str(), q.planned, double(q.worst));
        if (q.name != "Cars" && q.name != "Boats" && q.name != "Furniture" && q.name != "Army trucks" && q.name != "Service vehicles") CHECK_MESSAGE(q.standing == q.planned, q.name);
        CHECK_MESSAGE(q.standing == before[i], q.name);
        CHECK_MESSAGE(q.worst < 0.80f, q.name);
        if (q.worst >= 0.8f) for (ObjectId k = 0; k < s.p.objects().size(); ++k) if (s.d.siteOf(k) == static_cast<int>(i) && s.d.load(k) > 0.7f) { const Object& o = s.p.objects()[k]; std::printf("    %s at %.1f %.1f %.1f: %.2f\n", o.desc.name, double(o.curr.pos.x - q.centre.x), double(o.curr.pos.y - q.centre.y), double(o.curr.pos.z - q.centre.z), double(s.d.load(k))); }
    }
    std::printf("  %d parts in the new regions, %d in all, %d moving, %d objects\n", total, s.d.standing(), s.p.movingCount(), int(s.p.objects().size()));
    CHECK(s.p.movingCount() < 60);
}

TEST_CASE("wood and closed hulls float, stone and iron sink, and fire goes out") {
    Land s;
    auto drop = [&](MaterialId m, glm::vec3 at, float buoy, float fill) { ObjectDesc o; o.mat = m; o.size = glm::vec3(0.9f); o.at.pos = at; o.buoy = buoy; o.fill = fill; return s.p.add(o); };
    const ObjectId wood = drop(MaterialId::Wood, {170, 1, 230}, 0, 1), stone = drop(MaterialId::Stone, {180, 1, 230}, 0, 1), iron = drop(MaterialId::Steel, {190, 1, 230}, 0, 0.3f), drum = drop(MaterialId::Steel, {200, 1, 230}, 0.9f, 0.02f);
    s.run(1);
    CHECK(!s.w.takeSplashes().empty());
    s.run(9);
    for (ObjectId i : {wood, stone, iron, drum}) std::printf("  %s at %.2f m\n", material(s.p.get(i)->desc.mat).name, double(s.p.get(i)->curr.pos.y));
    CHECK(s.p.get(wood)->curr.pos.y > -2.0f);
    CHECK(s.p.get(drum)->curr.pos.y > -1.8f);
    CHECK(s.p.get(stone)->curr.pos.y < -8);
    CHECK(s.p.get(iron)->curr.pos.y < -8);
    s.f.heat(wood, 2);
    s.p.bodies().SetPosition(s.p.get(wood)->body, {170, -4, 230}, JPH::EActivation::Activate);
    s.run(0.5f);
    CHECK(!s.f.burns(wood));
}

TEST_CASE("a boat floats, drives and turns, and a car drowns") {
    Land s;
    const ObjectId boat = s.find("Boat", {155.5f, -1, 172});
    REQUIRE(boat != kNoObject);
    s.p.settle(false);
    s.run(6);
    const glm::vec3 a = s.p.get(boat)->curr.pos;
    std::printf("  the boat rests at %.2f m, up %.3f\n", double(a.y), double((s.p.get(boat)->curr.rot * glm::vec3(0, 1, 0)).y));
    CHECK(a.y > -2.0f);
    CHECK(a.y < -1.0f);
    REQUIRE(s.g.enter(boat));
    s.g.input.gas = 1;
    s.run(4);
    const float fast = s.g.speed(*s.g.driven());
    const glm::vec3 way = s.g.rotation(*s.g.driven(), 1) * glm::vec3(1, 0, 0);
    s.g.input.steer = 1;
    s.run(1.5f);
    const glm::vec3 now = s.g.rotation(*s.g.driven(), 1) * glm::vec3(1, 0, 0);
    std::printf("  %.1f m/s, turned %.0f degrees\n", double(fast), double(glm::degrees(std::acos(glm::clamp(glm::dot(way, now), -1.0f, 1.0f)))));
    CHECK(fast > 9);
    CHECK(glm::dot(way, now) < 0.8f);
    CHECK(glm::cross(way, now).y < 0);                       // to the right
    s.g.leave();
    REQUIRE(s.g.spawn(VehicleKind::Car, {104, 0.1f, 150}, -1.5707963f));       // down the slipway
    s.run(0.1f);
    REQUIRE(s.g.enter(s.g.vehicles().back().frame));
    s.g.input.gas = 1;
    s.run(6);
    const glm::vec3 car = s.p.get(s.g.driven()->frame)->curr.pos;
    std::printf("  the car is at %.1f, %.1f, %.1f\n", double(car.x), double(car.y), double(car.z));
    CHECK(s.g.driven()->flooded);
    CHECK(car.z > 156);
}

TEST_CASE("the freighter goes down when its hull is holed") {
    Land s;
    const int ship = s.site("Freighter");
    REQUIRE(ship >= 0);
    const ObjectId deck = s.find("Deck", {226, 1.8f, 172});
    const float before = s.p.get(deck)->curr.pos.y;
    for (float x : {212.0f, 226.0f, 238.0f}) s.d.explode({x, -3.5f, 178.8f}, 6);
    int gone = 0, plates = 0;
    for (ObjectId k = 0; k < s.p.objects().size(); ++k) if (std::string_view(s.p.objects()[k].desc.name) == "Hull plate" && s.d.siteOf(k) == ship) { ++plates; gone += !s.d.isStanding(k); }
    std::printf("  %d of %d hull plates gone\n", gone, plates);
    s.run(1);
    const std::string news = s.city.takeNews();
    CHECK(news == "The freighter is going down");
    for (int i = 0; i < 12; ++i) { s.run(2); const Object* q = s.p.get(deck); std::printf("%.2f ", q ? double(q->curr.pos.y) : -99.0); }
    const Object* o = s.p.get(deck);
    std::printf("  the deck went from %.1f to %.1f m\n", double(before), o ? double(o->curr.pos.y) : -99.0);
    CHECK((!o || o->curr.pos.y < before - 2));
}

TEST_CASE("the windmill turns until it falls, and the bell can be rung") {
    Land s;
    auto turning = [&](std::vector<DrawItem>& v) { v.clear(); s.city.moving(v); };
    std::vector<DrawItem> a, b;
    turning(a);
    s.run(1);
    turning(b);
    REQUIRE(a.size() == 16);                                 // the sails, and the radar of the base
    CHECK(glm::distance(a[0].pos, b[0].pos) > 0.2f);
    s.d.explode({146, 1, -134}, 25);
    s.d.explode({146, 1, -130}, 25);
    for (int i = 0; i < 80 && b.size() > 8; ++i) { s.run(0.1f); turning(b); }
    s.run(0.05f);
    CHECK(b.size() == 8);
    CHECK(s.find("Mill sail", {146, 0, -132}) != kNoObject);
    const ObjectId button = s.find("Button", {301, 1, -262});
    REQUIRE(s.city.hint(button));
    s.city.use(button);
    CHECK(s.city.takeRing());
}

TEST_CASE("the player swims, dives and climbs out at the quay") {
    Land s;
    Player me(s.p);
    auto swim = [&](float seconds, MoveInput in) { for (int i = 0; i < seconds * 60; ++i) { me.water = s.w.level(me.feet(1)); me.step(in); s.run(1.01f / 60); } };
    me.teleport({130, 0.5f, 168}, 0);
    if (const auto h = s.p.raycast({130, 0.5f, 168}, {0, -1, 0}, 20)) std::printf("  below: %s at %.1f\n", s.p.objects()[h->object].desc.name, double(h->point.y));
    swim(4, {});
    std::printf("  floating with the eyes at %.2f m, the water is at -1.6\n", double(me.eye(1).y));
    CHECK(me.swimming());
    CHECK(me.eye(1).y > -1.6f);
    CHECK(me.eye(1).y < -1.0f);
    MoveInput down;
    down.crouch = true;
    swim(4, down);
    CHECK(me.eye(1).y < -4);
    MoveInput up;
    up.move = {0, 1};                                        // yaw 0 looks north, at the quay
    up.jump = true;
    swim(9, up);
    std::printf("  and out at %.1f, %.1f, %.1f\n", double(me.feet(1).x), double(me.feet(1).y), double(me.feet(1).z));
    CHECK(me.feet(1).y > -0.1f);
    CHECK(me.feet(1).z < 164);
}

TEST_CASE("every golden gear hangs free, over ground or water") {
    Land s;
    int n = 0;
    for (const glm::vec3& at : District::finds()) {
        for (const Object& o : s.p.objects()) {
            if (!o.alive || glm::distance(o.curr.pos, at) > 60) continue;
            const glm::vec3 l = glm::abs(glm::inverse(o.curr.rot) * (at - o.curr.pos)), h = o.desc.size * 0.5f;
            CHECK_MESSAGE(!(l.x < h.x && l.y < h.y && l.z < h.z), n, " is inside ", o.desc.name);
        }
        const auto below = s.p.raycast(at, {0, -1, 0}, 3);
        CHECK_MESSAGE(below.has_value(), n);
        std::printf("  %2d: %.1f m over %s\n", n, below ? double(at.y - below->point.y) : -1.0, below ? s.p.objects()[below->object].desc.name : "nothing");
        ++n;
    }
}

TEST_CASE("three cameras: through the eyes, from behind, from the front") {
    Land s;
    Player me(s.p);
    me.teleport({166, 0.1f, 104}, 0.7f, 0.2f);
    for (int i = 0; i < 20; ++i) { me.step({}); me.update(0.1f); }
    const Camera look = me.gaze(1);
    CHECK(me.view() == Player::View::First);
    CHECK(glm::distance(me.camera(1, 1).pos, me.eye(1)) < 0.01f);
    me.nextView();
    for (int i = 0; i < 20; ++i) me.update(0.1f);
    CHECK(glm::dot(me.camera(1, 1).pos - me.eye(1), look.forward) < -2);
    CHECK(glm::dot(me.camera(1, 1).forward, look.forward) > 0.99f);
    me.nextView();
    for (int i = 0; i < 20; ++i) me.update(0.1f);
    CHECK(glm::dot(me.camera(1, 1).pos - me.eye(1), look.forward) > 2);
    CHECK(glm::dot(me.camera(1, 1).forward, look.forward) < -0.99f);
    CHECK(glm::dot(me.gaze(1).forward, look.forward) > 0.99f);              // tools still work where the player looks
    CHECK(glm::distance(me.gaze(1).pos, me.eye(1)) < 0.01f);
    me.nextView();
    CHECK(me.view() == Player::View::First);
}

TEST_CASE("a new boat comes to the harbour, or to the water in front of the player") {
    Land s;
    s.run(0.1f);
    auto fetch = [&](glm::vec3 feet, float yaw) {
        const auto got = s.g.fetch(VehicleKind::Boat, feet, yaw);
        REQUIRE(got);
        s.run(0.05f);
        REQUIRE(s.g.enter(got->frame));
        const glm::vec3 was = s.p.objects()[got->frame].curr.pos;
        s.g.input = {1, 0};
        s.run(4);
        CHECK(glm::distance(was, s.p.objects()[got->frame].curr.pos) > 8);      // it swims and drives
        CHECK(s.g.health(*s.g.driven()) > 0.9f);
        s.g.leave();
        return got->where;
    };
    CHECK(fetch({104, 0, 32}, 0) == Garage::Where::Harbour);
    CHECK(fetch({104, 0, 32}, 0) == Garage::Where::Harbour);                    // the first may still be there
    CHECK(fetch({180, 0, 162.5f}, 3.14159f) == Garage::Where::Here);            // from the quay, looking out to sea
}
