#include "game/district.h"
#include "tools/arsenal.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
#include <set>
using namespace fr;

namespace {
struct Range {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Fire f{p, d};
    Arsenal a{p, d, f};
    Aim aim{};
    Tool tool = Tool::Hands;
    bool held = false;
    double slowest = 0;
    Range() { k.build(); }
    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const auto t = std::chrono::steady_clock::now();
            a.step(tool, aim, held);
            k.step(); p.step(); d.step();
            f.step();
            for (auto& b : d.takeBlasts()) if (b.fuel) f.heatAround(b.at, 3, 1.5f);
            slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
        }
    }
    int site(const char* n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
    int lost(const char* n) const { return d.missing(site(n)); }
    glm::vec3 centre(const char* n) const { return d.sites()[size_t(site(n))].centre; }
    void look(glm::vec3 from, glm::vec3 at) { aim = {from, glm::normalize(at - from), from}; a.setAim(from); }
    std::string shoot(Tool t, int times = 1, float gap = 0.8f) { std::string s; tool = t; for (int i = 0; i < times; ++i) { s = a.press(t, aim); run(gap); } return s; }
    void hold(Tool t, float seconds) { tool = t; held = true; run(seconds); held = false; }
    ObjectId find(const char* n, glm::vec3 near) const {
        ObjectId best = kNoObject;
        for (ObjectId i = 0; i < p.objects().size(); ++i) { const Object& o = p.objects()[i]; if (o.alive && std::string(o.desc.name) == n && (best == kNoObject || glm::distance(o.curr.pos, near) < glm::distance(p.objects()[best].curr.pos, near))) best = i; }
        return best;
    }
    void report(const char* what, const char* n) { std::printf("  %-22s %-14s %3d of %3d lost, slowest step %.1f ms\n", what, n, lost(n), d.sites()[size_t(site(n))].planned, slowest); std::fflush(stdout); }
};
// In front of the workshop's street wall, on brickwork.
const glm::vec3 kStand{5, 1.6f, 42}, kWall{5.6f, 1.0f, 46.9f};
}

TEST_CASE("every tool is in exactly one set and has its texts") {
    int n = 0;
    std::set<Tool> seen;
    for (auto& s : toolSets()) for (Tool t : s.tools) { ++n; seen.insert(t); CHECK(std::string(info(t).name).size() > 2); CHECK(toolSets()[size_t(setOf(t))].name == s.name); }
    CHECK(n == kToolCount);
    CHECK(seen.size() == size_t(kToolCount));
    CHECK(std::string(info(Tool::Extinguisher).name) == "Extinguisher");
}
TEST_CASE("guns break walls") {
    for (Tool t : {Tool::Scatter, Tool::Rifle, Tool::Cannon}) {
        Range r;
        r.look(kStand, kWall);
        r.shoot(t, 4);
        r.run(3);
        r.report(info(t).name, "Workshop");
        CHECK(r.lost("Workshop") >= 1);
        CHECK(r.lost("Workshop") < 60);
    }
    Range r;
    r.look(kStand, kWall);
    r.hold(Tool::Rotary, 4);
    r.report("Rotary gun", "Workshop");
    CHECK(r.lost("Workshop") >= 1);
    // The rifle goes through the front and the back wall.
    Range q;
    q.look({5.6f, 1.2f, 42}, {5.6f, 1.2f, 53});
    q.shoot(Tool::Rifle, 3);
    int front = 0, back = 0;
    for (const Object& o : q.p.objects()) if (o.alive && o.damage > 0 && o.desc.mat == MaterialId::Brick) ++(o.curr.pos.z < 50 ? front : back);
    std::printf("  rifle: %d front, %d back marked, %d lost\n", front, back, q.lost("Workshop"));
    CHECK(front + back + q.lost("Workshop") >= 2);
}
TEST_CASE("a pipe bomb goes off on the first thing it hits, and not before") {
    Range r;
    r.look({5, 1.6f, 30}, kWall + glm::vec3(0, 1.5f, 0));
    r.shoot(Tool::Pipe, 1, 0.05f);
    r.run(0.3f);
    CHECK(r.a.busy() == 1);                                  // on its way
    CHECK(r.lost("Workshop") == 0);
    r.run(0.7f);
    CHECK(r.a.busy() == 0);
    r.run(2);
    r.report("Pipe bomb", "Workshop");
    CHECK(r.lost("Workshop") > 3);
    // Straight at the ground, and high up into the air.
    r.look({5, 1.6f, 30}, {5, 0, 32});
    r.shoot(Tool::Pipe, 1, 0.4f);
    CHECK(r.a.busy() == 0);
    r.look({5, 1.6f, 30}, {5, 40, 34});
    r.shoot(Tool::Pipe, 1, 1.5f);
    CHECK(r.a.busy() == 1);
    r.run(6);
    CHECK(r.a.busy() == 0);
}
TEST_CASE("explosives go off when they should") {
    for (Tool t : {Tool::Grenade, Tool::Pipe, Tool::Rocket, Tool::Bomb}) {
        Range r;
        r.look(kStand, kWall);
        r.shoot(t, 1, 0.2f);
        if (t == Tool::Bomb) { r.run(4); CHECK(r.lost("Workshop") == 0); r.run(3); }
        r.run(4);
        r.report(info(t).name, "Workshop");
        CHECK(r.lost("Workshop") > 3);
        CHECK(r.a.busy() == 0);
    }
    Range s;
    s.look({10, 1.6f, 38}, s.centre("Workshop") + glm::vec3(0, 3, 0));
    s.shoot(Tool::Strike);
    s.run(9);
    s.report("Air strike", "Workshop");
    CHECK(s.lost("Workshop") > 60);
    Range n;                                                 // a can does nothing until it is shot
    n.look(kStand, {5, 0.1f, 46.0f});
    n.shoot(Tool::Nitro, 1);
    n.run(5);
    const ObjectId can = n.find("Nitro can", kWall);
    REQUIRE(can != kNoObject);
    CHECK(n.lost("Workshop") == 0);
    n.look(kStand, n.p.objects()[can].curr.pos);
    n.shoot(Tool::Rifle);
    n.run(3);
    n.report("Nitro can", "Workshop");
    CHECK(n.lost("Workshop") > 10);
}
TEST_CASE("the jackhammer and the laser cut through") {
    Range r;
    r.look({kWall.x, 1.5f, 44.8f}, kWall);
    r.hold(Tool::Drill, 5);
    r.report("Jackhammer", "Workshop");
    CHECK(r.lost("Workshop") >= 1);
    Range l;                                                 // through the legs of the water tower from afar
    const glm::vec3 c = l.centre("Water tower");
    for (float x : {-1.6f, 1.6f}) { l.look(c + glm::vec3(x, 1.6f, 25), c + glm::vec3(x, 1.2f, 1.6f)); l.hold(Tool::Laser, 1); }
    l.run(8);
    l.report("Laser", "Water tower");
    CHECK(l.lost("Water tower") > 10);
}
TEST_CASE("boosters lift a car and winches pull a leg away") {
    Range r;
    const ObjectId car = r.find("Car body", {146, 1, 29});
    const glm::vec3 at = r.p.objects()[car].curr.pos;
    for (float x : {-1.2f, 1.2f}) { r.look(at + glm::vec3(x, 0.2f, -5), at + glm::vec3(x, 0, 0)); r.shoot(Tool::Booster, 1, 0.3f); }
    CHECK(r.a.boosters().size() == 2);
    CHECK(r.a.ignite() == 2);
    float far = 0, high = 0;                                 // the furthest it gets: where it ends depends on what it bounces off
    for (int i = 0; i < 30; ++i) {
        r.run(0.1f);
        if (const Object* o = r.p.get(car)) { far = std::max(far, glm::distance(o->curr.pos, at)); high = std::max(high, o->curr.pos.y - at.y); }
    }
    std::printf("  boosters move the car %.1f m and lift it %.1f m\n", double(far), double(high));
    CHECK(far > 6);
    CHECK(high > 1.2f);                                      // more or less, depending on what it meets on its way
    r.run(6);
    CHECK(r.a.boosters().empty());

    Range w;
    const glm::vec3 c = w.centre("Water tower");
    for (float x : {-1.6f, 1.6f}) {
        w.look(c + glm::vec3(x, 1.6f, 12), c + glm::vec3(x, 1.5f, 1.6f));
        w.shoot(Tool::Winch, 1, 0.3f);
        w.look(c + glm::vec3(x, 1.6f, 12), c + glm::vec3(x, 0, 14.5f));
        w.shoot(Tool::Winch, 1, 0.3f);
    }
    CHECK(w.a.cables().size() == 2);
    w.run(5);
    CHECK(w.lost("Water tower") == 0);                       // a slack cable does nothing
    CHECK(w.a.reel());
    w.run(12);
    w.report("Winch", "Water tower");
    CHECK(w.lost("Water tower") > 4);
}
TEST_CASE("fire eats the barn, leaves brick alone and can be put out") {
    Range r;
    const glm::vec3 c = r.centre("Timber barn");
    CHECK(r.lost("Timber barn") == 0);
    r.look(c + glm::vec3(-6, 1.6f, -8), c + glm::vec3(-2.6f, 0.8f, -3));
    r.hold(Tool::Flame, 3);
    std::printf("  %d burning after three seconds\n", r.f.burning());
    CHECK(r.f.burning() > 0);
    int most = 0;
    for (int i = 0; i < 18; ++i) { r.run(5); most = std::max(most, r.f.burning()); if (i % 3 == 2) { std::printf("  %3d s: %d burning, ", (i + 1) * 5, r.f.burning()); r.report("Fire", "Timber barn"); } }
    CHECK(r.lost("Timber barn") > 40);
    CHECK(most <= Fire::kMost);
    Range b;
    b.look(kStand, kWall);
    b.hold(Tool::Flame, 5);
    b.run(5);
    CHECK(b.lost("Workshop") <= 2);
    Range e;
    e.look(c + glm::vec3(-6, 1.6f, -8), c + glm::vec3(-2.6f, 0.8f, -3));
    e.hold(Tool::Flame, 3);
    e.hold(Tool::Extinguisher, 3);
    e.run(20);
    std::printf("  put out: %d burning, %d lost\n", e.f.burning(), e.lost("Timber barn"));
    CHECK(e.f.burning() == 0);
    CHECK(e.lost("Timber barn") <= 3);
}
