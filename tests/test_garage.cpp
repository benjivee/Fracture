#include "game/district.h"
#include "game/garage.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Road {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Garage g{p, d};
    double slowest = 0;
    Road() { k.build(); }
    void run(float seconds, DriveInput in = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const auto t = std::chrono::steady_clock::now();
            g.input = in;
            k.step(); g.step(); p.step(); d.step();
            slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
        }
    }
    bool get(VehicleKind kind, glm::vec3 at, float yaw) {
        if (!g.spawn(kind, at, yaw)) return false;
        run(1);
        return g.enter(g.vehicles().back().frame);
    }
    glm::vec3 at() const { return p.objects()[g.driven()->frame].curr.pos; }
    float speed() const { return g.speed(*g.driven()); }
    glm::vec3 ahead() const { return g.rotation(*g.driven(), 1) * glm::vec3(1, 0, 0); }
    float level() const { return (g.rotation(*g.driven(), 1) * glm::vec3(0, 1, 0)).y; }
    int site(const char* n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
    int lost(const char* n) const { return d.missing(site(n)); }
};
const glm::vec3 kStreet{104, 0, 32};                         // the main street runs along x from here
}

TEST_CASE("every vehicle drives, steers and stops") {
    for (int i = 0; i < static_cast<int>(VehicleKind::Count); ++i) {
        const VehicleModel& m = vehicleModel(static_cast<VehicleKind>(i));
        CAPTURE(m.name);
        if (m.fly != VehicleModel::Fly::No) continue;         // test_military.cpp
        Road r;
        REQUIRE(r.get(static_cast<VehicleKind>(i), kStreet, 0));
        const float rest = r.at().y;
        CHECK(std::abs(rest - m.pieces[0].at.y) < 0.12f);     // sits on its springs as drawn
        const float mass = r.p.bodyMass(r.g.driven()->frame);
        r.run(4, {1, 0});
        const float v = r.speed();
        CHECK(v > m.topSpeed * 0.7f);
        CHECK(std::abs(r.at().z - 32) < 1.0f);                // straight ahead
        CHECK(r.level() > 0.97f);
        const float x = r.at().x;
        r.run(4, {0, 0, true});
        const float way = r.at().x - x;
        CHECK(std::abs(r.speed()) < 0.3f);
        std::printf("  %-13s %6.0f kg  %4.1f m/s after 4 s, stops in %4.1f m, rides %+.2f m\n", m.name, static_cast<double>(mass), static_cast<double>(v), static_cast<double>(way), static_cast<double>(rest - m.pieces[0].at.y));
        r.run(1.6f, {-1, 0});
        CHECK(r.speed() < -1.0f);                             // backwards
        r.run(1.5f, {0, 0, true});
        const glm::vec3 was = r.ahead();
        r.run(1.2f, {0.6f, 1});
        CHECK(glm::cross(was, r.ahead()).y < -0.2f);          // to the right
        CHECK(r.level() > 0.9f);
        CHECK(r.g.health(*r.g.driven()) > 0.9f);
    }
}

TEST_CASE("the bulldozer turns on the spot and the racer is quick with a boost") {
    Road r;
    REQUIRE(r.get(VehicleKind::Bulldozer, kStreet, 0));
    const glm::vec3 a = r.at(), was = r.ahead();
    r.run(1.2f, {0, -1});
    CHECK(glm::distance(a, r.at()) < 0.8f);
    CHECK(glm::cross(was, r.ahead()).y > 0.5f);               // to the left
    Road q;
    REQUIRE(q.get(VehicleKind::Racer, kStreet, 0));
    q.run(3.0f, {1, 0, false, true});
    CHECK(q.speed() > 34);
    CHECK(q.level() > 0.97f);
}

TEST_CASE("a parked city car can be driven away and left") {
    Road r;
    ObjectId car = kNoObject;
    for (ObjectId i = 0; i < r.p.objects().size(); ++i) if (const Object& o = r.p.objects()[i]; o.alive && std::string(o.desc.name) == "Car" && glm::distance(o.curr.pos, glm::vec3(163, 0.5f, 0)) < 2) car = i;
    REQUIRE(car != kNoObject);
    r.run(1);
    const auto body = r.p.bodyMembers(car);
    REQUIRE(r.g.frameOf(body.back()) == car);
    REQUIRE(r.g.enter(car));
    CHECK(r.ahead().z > 0.99f);
    CHECK(r.p.bodyMembers(car).size() == body.size() - 4);    // the wheels are the garage's now
    const glm::vec3 from = r.at();
    r.run(1.2f, {1, 0});                                      // not as far as the next one
    CHECK(glm::distance(from, r.at()) > 4);
    r.run(3, {0, 0, true});
    const glm::vec3 out = r.g.leave();
    CHECK(r.g.driven() == nullptr);
    CHECK(out.y > -0.2f);
    CHECK(out.y < 0.6f);
    CHECK(glm::distance(glm::vec2(out.x, out.z), glm::vec2(r.p.objects()[car].curr.pos.x, r.p.objects()[car].curr.pos.z)) > 1.2f);
    r.run(3);
    CHECK_FALSE(r.p.bodies().IsActive(r.p.objects()[car].body));   // parked for good, and costs nothing
}

TEST_CASE("vehicles go through walls") {
    // The street wall of the workshop, straight on.
    for (VehicleKind k : {VehicleKind::Racer, VehicleKind::Car, VehicleKind::RamTruck, VehicleKind::Bulldozer, VehicleKind::RocketTruck}) {
        Road r;
        CAPTURE(vehicleModel(k).name);
        REQUIRE(r.get(k, {8.0f, 0, 32}, -1.5707963f));
        r.run(k == VehicleKind::Bulldozer ? 7.0f : 5.5f, {1, 0});
        const bool alive = r.g.driven() != nullptr;
        const float health = alive ? r.g.health(*r.g.driven()) : 0, z = alive ? r.at().z : 0;
        r.run(4);
        std::printf("  %-13s workshop %3d of %3d parts lost, reached z %.1f, condition %3.0f%%, slowest step %.0f ms\n", vehicleModel(k).name, r.lost("Workshop"), r.d.sites()[size_t(r.site("Workshop"))].planned, static_cast<double>(z), static_cast<double>(health * 100), r.slowest);
        CHECK(r.lost("Workshop") > (k == VehicleKind::RamTruck || k == VehicleKind::Bulldozer ? 15 : 4));
        if (k == VehicleKind::RamTruck || k == VehicleKind::Bulldozer) { CHECK(alive); CHECK(health > 0.5f); }
    }
}

TEST_CASE("a vehicle that is hit too hard blows up, one on its roof can be righted, and old ones make room") {
    Road r;
    REQUIRE(r.get(VehicleKind::Car, kStreet, 0));
    r.p.bodies().SetRotation(r.p.objects()[r.g.driven()->frame].body, toJolt(glm::angleAxis(3.1f, glm::vec3(1, 0, 0))), JPH::EActivation::Activate);
    r.run(2);
    CHECK(r.level() < 0);
    r.g.upright();
    r.run(2);
    CHECK(r.level() > 0.95f);
    r.d.explode(r.at() + glm::vec3(0, -0.2f, 1.2f), 12);
    r.run(0.5f);
    CHECK(r.g.driven() == nullptr);
    CHECK(r.g.takeWreck().has_value());
    int made = 0;
    for (int i = 0; i < 15; ++i) made += r.g.spawn(VehicleKind::Car, {100.0f + 5 * static_cast<float>(i), 0.1f, 32}, 0);
    CHECK(made == 15);
    r.run(1);
    CHECK(static_cast<int>(r.g.vehicles().size()) <= Garage::kMaxSpawned);
}
