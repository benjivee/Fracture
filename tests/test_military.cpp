// The Military Base: its buildings stand, its aircraft fly, its bombs go off, and the crane swings its ball.
#include "game/disasters.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/military.h"
#include "physics/land.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Base {
    Physics p;
    Destruction d{p};
    District k{p, d};
    Garage g{p, d};
    Fire f{p, d};
    Disasters x{p, d, f};
    int most = 0;
    double slowest = 0, spent = 0;
    Base() { k.build(); }
    ~Base() { d.clear(); }
    void run(float seconds, DriveInput in = {}) {
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const auto t = std::chrono::steady_clock::now();
            g.input = in;
            in.swing = false;
            g.step(); k.step(); x.step(); p.step(); d.step(); f.step();
            most = std::max(most, p.movingCount());
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
            slowest = std::max(slowest, ms);
            spent += ms;
        }
    }
    bool get(VehicleKind kind, glm::vec3 at, float yaw) { if (!g.spawn(kind, at, yaw)) return false; run(1); return g.enter(g.vehicles().back().frame); }
    glm::vec3 at() const { return p.objects()[g.driven()->frame].curr.pos; }
    int site(std::string_view n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
};
glm::vec3 to(float yaw, float up) { return glm::normalize(glm::vec3(std::cos(yaw), up, -std::sin(yaw))); }
}

TEST_CASE("the base stands, and everything the army parked is there") {
    Base b;
    parkMilitary(b.g);
    CHECK(b.g.vehicles().size() == 12);
    b.run(6);
    for (const char* n : {"Hangar 1", "Hangar 2", "Hangar 3", "Control tower", "Bomb store", "Ammunition store", "Headquarters", "Barracks 1", "Barracks 3", "Guard tower 1", "Radar", "Guard house", "Tank workshop"}) {
        const int s = b.site(n);
        CAPTURE(n);
        REQUIRE(s >= 0);
        CHECK(b.d.missing(s) == 0);
        std::printf("  %-17s %4d parts, load %.2f\n", n, b.d.sites()[size_t(s)].planned, static_cast<double>(b.d.sites()[size_t(s)].worst));
        CHECK(b.d.sites()[size_t(s)].worst < 0.95f);
    }
    CHECK(b.g.vehicles().size() == 12);
    CHECK(b.p.movingCount() < 12);
    for (const auto& v : b.g.vehicles()) {
        CAPTURE(v.model->name);
        CHECK(b.g.health(v) == 1);
        CHECK(b.p.bodyMembers(v.frame).size() == v.model->pieces.size());
        std::printf("  %-15s %6.0f kg at %.0f %.2f %.0f\n", v.model->name, static_cast<double>(b.p.bodyMass(v.frame)), static_cast<double>(b.p.objects()[v.frame].curr.pos.x), static_cast<double>(b.p.objects()[v.frame].curr.pos.y - v.model->pieces[0].at.y), static_cast<double>(b.p.objects()[v.frame].curr.pos.z));
    }
}

TEST_CASE("the halls inside the rock are rooms, and what stands in them can leave") {
    Base b;
    parkMilitary(b.g);
    // Rock above every hall, a ceiling below it, a floor to stand on, and walls all round.
    for (float c : land::kHalls) for (float x = -12; x <= 12; x += 4) for (float z = -396; z < -367; z += 4) {
        CAPTURE(c + x); CAPTURE(z);
        const auto sky = b.p.raycast({c + x, 60, z}, {0, -1, 0}, 80), up = b.p.raycast({c + x, 9.65f, z}, {0, 1, 0}, 40);
        REQUIRE(sky); REQUIRE(up);
        CHECK(sky->point.y > 13);
        CHECK(up->point.y < 10.5f);
        CHECK(land::cave({c + x, 1, z}));
        CHECK(!land::cave({c + x, sky->point.y, z}));
    }
    const float c = land::kHalls[1];
    for (float x = -12; x <= 12; x += 4) for (float z = -340; z < -319; z += 4) {
        const auto down = b.p.raycast({c + x, -1.5f, z}, {0, -1, 0}, 40), up = b.p.raycast({c + x, -1.5f, z}, {0, 1, 0}, 40);
        REQUIRE(down); REQUIRE(up);
        CHECK(down->point.y > -6.2f);
        CHECK(up->point.y < 0.1f);
    }
    // The way down is open and even.
    float last = 0;
    for (float z = -398; z < -326; z += 0.5f) {
        const auto down = b.p.raycast({c, last + 1.6f, z}, {0, -1, 0}, 5);
        CAPTURE(z);
        if (z > -391.5f && z < -371.5f) continue;              // the bomber
        REQUIRE(down);
        CHECK(std::abs(down->point.y - last) < 0.25f);
        last = down->point.y;
        CHECK(b.p.inside({c, last + 1.3f, z}, {2.5f, 1.0f, 0.1f}, {1, 0, 0, 0}, kNoObject).empty());
    }
    CHECK(last == doctest::Approx(-6).epsilon(0.02));
    // Nothing that lies down there is lifted to the top of the mountain.
    ObjectDesc o;
    o.size = glm::vec3(0.6f);
    o.mat = MaterialId::Wood;
    o.at.pos = {c, -4, -328};
    const ObjectId box = b.p.add(o);
    o.at.pos = {land::kHalls[0], 3, -372};
    const ObjectId box2 = b.p.add(o);
    b.run(3);
    CHECK(b.p.objects()[box].curr.pos.y == doctest::Approx(-5.7f).epsilon(0.02));
    CHECK(b.p.objects()[box2].curr.pos.y == doctest::Approx(0.3f).epsilon(0.1));
    // The bomber rolls out between the walls, and a tank through its gate.
    for (VehicleKind kind : {VehicleKind::Bomber, VehicleKind::Stealth, VehicleKind::Tank}) {
        for (const auto& v : b.g.vehicles()) if (v.model == &vehicleModel(kind) && std::abs(b.p.objects()[v.frame].curr.pos.x - (kind == VehicleKind::Tank ? land::kHalls[0] : kind == VehicleKind::Stealth ? land::kHalls[2] : c)) < 1) { b.g.enter(v.frame); break; }
        REQUIRE(b.g.driven());
        CAPTURE(b.g.driven()->model->name);
        for (int i = 0; i < 60 && b.at().z > -412; ++i) b.run(0.25f, {0.5f, 0, false, false, to(1.5707963f, 0)});
        std::printf("  the %s is out at %.0f, health %.2f\n", b.g.driven()->model->name, static_cast<double>(b.at().z), static_cast<double>(b.g.health(*b.g.driven())));
        CHECK(b.at().z < -411);
        CHECK(b.g.health(*b.g.driven()) > 0.99f);
        b.run(2, {-1, 0});
        b.g.leave();
    }
    for (const char* n : {"Hangar 1", "Hangar 2"}) CHECK(b.d.missing(b.site(n)) == 0);
}

TEST_CASE("the rocks at the gates, the gates, the nets and the lamps of the base break") {
    Base b;
    b.run(3);
    for (const char* n : {"Rocks at the gates", "Vault door", "Net over the jet", "Net over the gate", "Hangar 1", "Bomb store"}) {
        const int s = b.site(n);
        CAPTURE(n);
        REQUIRE(s >= 0);
        CHECK(b.d.missing(s) == 0);
    }
    for (const char* n : {"Boulder", "Vault door", "Blast door", "Lamp", "Camouflage net", "Pole", "Warning sign"}) {
        CAPTURE(n);
        int tried = 0, broke = 0;
        for (ObjectId i = 0; i < b.p.objects().size() && tried < 4; ++i) {
            const Object& o = b.p.objects()[i];
            if (!o.alive || !o.desc.structural || o.desc.dynamic || std::string_view(o.desc.name) != n || o.curr.pos.z > -300 || o.curr.pos.x > 40) continue;
            ++tried;
            const int cut = b.d.missing(b.d.siteOf(i));
            b.d.hit(i, o.curr.pos, {0, 0, 1}, 3e6f, 0);
            b.run(0.3f);
            broke += !b.p.objects()[i].alive || b.p.objects()[i].desc.dynamic || b.d.missing(b.d.siteOf(i)) > cut;
        }
        std::printf("  %-15s %d of %d broke\n", n, broke, tried);
        CHECK(tried > 0);
        CHECK(broke == tried);
    }
}

TEST_CASE("both planes take off, turn, and land again") {
    for (VehicleKind kind : {VehicleKind::Bomber, VehicleKind::Stealth, VehicleKind::Jet}) {
        Base b;
        const VehicleModel& m = vehicleModel(kind);
        CAPTURE(m.name);
        REQUIRE(b.get(kind, {-278, 0.02f, -481}, 0));
        float roll = 0;
        for (int i = 0; i < 40 && b.g.driven()->cruise <= 0; ++i) { b.run(0.25f, {1, 0, false, false, to(0, 0.15f)}); roll = b.at().x + 278; }
        CHECK(b.g.driven()->cruise > 0);
        CHECK(roll < 160);
        b.run(4, {1, 0, false, false, to(0, 0.35f)});
        REQUIRE(b.g.driven());
        const float high = b.g.height(*b.g.driven());
        CHECK(high > 25);
        std::printf("  %s: %.0f m of runway, %.0f m high after 4 s\n", m.name, static_cast<double>(roll), static_cast<double>(high));
        // All the way round to the west, and back again towards the runway.
        float t = 0;
        while (b.at().x < -84 && t < 10) { b.run(0.5f, {0, 0, false, false, to(0, 0)}); t += 0.5f; }
        for (t = 0; t < 30 && b.g.velocity(*b.g.driven()).x > -10; t += 0.5f) b.run(0.5f, {0, 0, false, false, to(-1.57f, 0.02f)}), b.run(0.5f, {0, 0, false, false, to(3.14f, 0.02f)});
        CHECK(b.g.velocity(*b.g.driven()).x < -10);
        CHECK(b.g.health(*b.g.driven()) == 1);
        std::printf("  turned round after %.0f s\n", static_cast<double>(t));
    }
}

TEST_CASE("a plane flies by its wings: it leans to turn, falls when it is too slow, and is caught again") {
    for (VehicleKind kind : {VehicleKind::Bomber, VehicleKind::Stealth, VehicleKind::Jet, VehicleKind::Airliner}) {
        Base b;
        const VehicleModel& m = vehicleModel(kind);
        CAPTURE(m.name);
        REQUIRE(b.get(kind, {-278, 0.02f, -481}, 0));
        for (int i = 0; i < 60 && b.g.driven()->cruise <= 0; ++i) b.run(0.25f, {1, 0, false, false, to(0, 0.1f)});
        REQUIRE(b.g.driven()->cruise > 0);
        for (int i = 0; i < 40 && b.at().y < 120; ++i) b.run(0.5f, {1, 0, false, false, to(-0.7f, 0.30f)});
        REQUIRE(b.g.driven());
        const float high = b.at().y;
        CHECK(high > 100);
        b.run(2, {1, 0, false, false, to(-0.7f, 0)});
        // Straight and level: no lean, one time its own weight.
        CHECK(std::abs(b.g.driven()->bank) < 0.15f);
        CHECK(b.g.driven()->pull == doctest::Approx(1).epsilon(0.25));
        // Round: it leans to that side and the wings carry more.
        b.run(1.2f, {1, 0, false, false, to(-2.6f, 0)});
        CHECK(std::abs(b.g.driven()->bank) > 0.5f);
        CHECK(b.g.driven()->pull > 1.4f);
        for (int i = 0; i < 30 && std::abs(b.g.driven()->bank) > 0.1f; ++i) b.run(0.25f, {1, 0, false, false, to(-2.6f, 0)});
        // Nose high up without power: it gets slower, lets go and drops.
        float least = 99, before = b.at().y;
        bool stalled = false;
        for (int i = 0; i < 60; ++i) { b.run(0.25f, {-1, 0, true, false, to(-2.6f, 0.7f)}); least = std::min(least, glm::length(b.g.velocity(*b.g.driven()))); stalled = stalled || b.g.driven()->stalling; before = std::max(before, b.at().y); if (stalled && b.g.velocity(*b.g.driven()).y < -3) break; }
        CHECK(stalled);
        CHECK(least < m.lift);
        CHECK(b.g.velocity(*b.g.driven()).y < 0);
        // Nose down, full power: it flies again.
        const float low = b.at().y;
        b.run(3, {1, 0, false, false, to(-2.6f, -0.35f)});
        b.run(3, {1, 0, false, false, to(-2.6f, 0.1f)});
        REQUIRE(b.g.driven());
        CHECK(!b.g.driven()->stalling);
        CHECK(b.g.velocity(*b.g.driven()).y > 0);
        CHECK(b.g.health(*b.g.driven()) == 1);
        std::printf("  %s: %.0f m high, slowest %.0f m/s, let go at %.0f m, flies again at %.0f m with %.0f m/s\n", m.name, double(before), double(least), double(low), double(b.at().y), double(glm::length(b.g.velocity(*b.g.driven()))));
    }
}

TEST_CASE("the fighter jet breaks the sound barrier, and its boom breaks windows close by") {
    auto pass = [](float high) {                             // over the west of the city, towards the sea
        Base b;
        REQUIRE(b.get(VehicleKind::Jet, {-278, 0.02f, -481}, 0));
        while (b.g.driven()->cruise <= 0) b.run(0.25f, {1, 0, false, false, to(0, 0.1f)});
        b.run(3, {1, 0, false, false, to(0, 0.4f)});
        CHECK(!b.g.driven()->super);
        CHECK(b.g.speed(*b.g.driven()) < Garage::kSound * 0.6f);      // not without the afterburner
        CHECK(b.d.boomed() == 0);
        float fast = 0, t = 0;
        for (; t < 7 && b.g.driven(); t += 0.1f) {
            const bool first = b.at().x < 60;
            b.run(0.1f, {1, 0, false, t > 1, glm::normalize(glm::vec3(first ? 100 : 900, first ? high + 40 : high, -60) - b.at())});
            if (b.g.driven()) fast = std::max(fast, b.g.speed(*b.g.driven()));
        }
        REQUIRE(b.g.driven());                               // it met nothing on the way
        CHECK(b.g.driven()->super);
        CHECK(b.g.takeBoom());
        CHECK(fast > Garage::kSound * 1.1f);
        CHECK(b.g.health(*b.g.driven()) == 1);               // and its own cockpit is whole
        std::printf("  %.0f m high, %.0f m/s: %d windows burst, slowest step %.1f ms\n", double(high), double(fast), b.d.boomed(), b.slowest);
        // Without the afterburner it falls back below the speed of sound.
        for (int i = 0; i < 40 && b.g.driven() && b.g.driven()->super; ++i) b.run(0.5f, {-1, 0, false, false, to(1.5f, 0.1f)});
        REQUIRE(b.g.driven());
        CHECK(!b.g.driven()->super);
        return b.d.boomed();
    };
    const int low = pass(40), high = pass(150);
    CHECK(low > 60);
    CHECK(low > high * 3);
}

TEST_CASE("a plane lands on the runway and rolls to a stop") {
    for (VehicleKind kind : {VehicleKind::Bomber, VehicleKind::Stealth, VehicleKind::Jet}) {
        Base b;
        const VehicleModel& m = vehicleModel(kind);
        CAPTURE(m.name);
        REQUIRE(b.get(kind, {-278, 0.02f, -481}, 0));
        for (int i = 0; i < 50 && b.g.driven()->cruise <= 0; ++i) b.run(0.25f, {1, 0, false, false, to(0, 0.1f)});
        REQUIRE(b.g.driven()->cruise > 0);
        b.run(1.0f, {-1, 0, false, false, to(0, 0.12f)});
        const float top = b.g.height(*b.g.driven());
        float t = 0;
        while (b.g.driven() && b.g.driven()->cruise > 0 && t < 12) { b.run(0.25f, {-1, 0, false, false, to(0, -0.12f)}); t += 0.25f; }
        REQUIRE(b.g.driven());
        CHECK(b.g.driven()->cruise <= 0);
        b.run(5, {-1, 0, false, false, to(0, -0.12f)});
        std::printf("  %s: down from %.0f m after %.1f s, stands at x %.0f, condition %.2f\n", m.name, static_cast<double>(top), static_cast<double>(t), static_cast<double>(b.at().x), static_cast<double>(b.g.health(*b.g.driven())));
        CHECK(b.g.health(*b.g.driven()) > 0.8f);
        CHECK(std::abs(b.g.speed(*b.g.driven())) < 8);
    }
}

TEST_CASE("the helicopter goes up, along, round and down") {
    Base b;
    REQUIRE(b.get(VehicleKind::Helicopter, {-278, 0.02f, -432}, 0));
    CHECK(b.g.height(*b.g.driven()) < 1.2f);
    b.run(4, {0, 0, true});
    const float high = b.g.height(*b.g.driven());
    CHECK(high > 12);
    b.run(3, {});
    CHECK(std::abs(b.g.height(*b.g.driven()) - high) < 6);  // it hangs still
    const float x = b.at().x;
    b.run(4, {1, 0});
    CHECK(b.at().x - x > 40);
    b.run(2, {0, 1});
    const glm::vec3 a = b.g.rotation(*b.g.driven(), 1) * glm::vec3(1, 0, 0);
    CHECK(a.z > 0.05f);                                      // D turns right
    b.run(2, {});
    b.run(14, {0, 0, false, true});
    CHECK(b.g.driven()->grounded);
    CHECK(b.g.health(*b.g.driven()) > 0.95f);
    std::printf("  %.0f m high after 4 s, %.0f m along, health %.2f\n", static_cast<double>(high), static_cast<double>(b.at().x - x), static_cast<double>(b.g.health(*b.g.driven())));
}

TEST_CASE("a plane that flies into a tower breaks it and blows up") {
    Base b;
    REQUIRE(b.get(VehicleKind::Jet, {-278, 0.02f, -481}, 0));
    while (b.g.driven()->cruise <= 0) b.run(0.25f, {1, 0, false, false, to(0, 0.1f)});
    b.run(2, {1, 0, false, false, to(0, 0.3f)});
    const int s = b.site("Crown building");
    for (int i = 0; i < 260 && b.g.driven(); ++i) { const glm::vec3 v = b.d.sites()[size_t(s)].centre + glm::vec3(0, 20, 0) - b.at(); b.run(0.1f, {1, 0, false, false, glm::normalize(v)}); }
    CHECK(!b.g.driven());
    CHECK(b.g.takeWreck());
    b.run(6);
    std::printf("  the tower lost %d of %d\n", b.d.missing(s), b.d.sites()[size_t(s)].planned);
    CHECK(b.d.missing(s) > 10);
}

TEST_CASE("a nuclear bomb falls where the ring says and flattens what is around") {
    Base b;
    const auto aim = b.x.fallsTo({262, 100, 40}, {0, 0, -5});
    REQUIRE(aim);
    REQUIRE(b.x.dropNuke({262, 100, 40}, {0, 0, -5}));
    CHECK(!b.x.dropNuke({262, 100, 40}, {0, 0, -5}));        // one at a time
    while (b.x.clouds().empty()) b.run(0.1f);
    CHECK(glm::distance(b.x.clouds()[0].at, *aim) < 6);
    b.slowest = b.spent = 0;
    b.run(10);
    const auto gone = b.d.missing();
    int hurt = 0, down = 0;
    for (size_t i = 0; i < gone.size(); ++i) if (const auto& s = b.d.sites()[i]; !s.small && gone[i] > s.planned / 50) { ++hurt; down += gone[i] * 2 > s.planned; std::printf("    %-16s lost %4d of %4d, %.0f m away\n", s.name.c_str(), gone[i], s.planned, static_cast<double>(glm::distance(s.centre, b.x.clouds()[0].at))); }
    std::printf("  %d hurt, %d down, at most %d moving, slowest step %.0f ms, 10 s took %.1f s\n", hurt, down, b.most, b.slowest, b.spent / 1000);
    CHECK(down >= 4);
    CHECK(b.d.missing(b.site("Hospital")) < b.d.sites()[size_t(b.site("Hospital"))].planned);
    b.run(1);
    CHECK(b.x.armed());
}

TEST_CASE("a hard knock sets off a bomb in the store") {
    Base b;
    ObjectId nuke = kNoObject;
    for (ObjectId i = 0; i < b.p.objects().size(); ++i) if (b.p.objects()[i].alive && std::string_view(b.p.objects()[i].desc.name) == "Nuclear bomb") nuke = i;
    REQUIRE(nuke != kNoObject);
    b.run(1);
    CHECK(b.x.clouds().empty());
    b.d.hit(nuke, b.p.objects()[nuke].curr.pos, {0, -1, 0}, 9000, 0);
    b.run(8);
    CHECK(b.x.clouds().size() == 1);
    CHECK(b.d.missing(b.site("Hangar 2")) > 20);              // right above it
    CHECK(b.d.missing(b.site("Control tower")) > 5);
}

TEST_CASE("the wrecking crane swings its ball through a wall") {
    Base b;
    const int s = b.site("Guard house");
    const glm::vec3 at = b.d.sites()[size_t(s)].centre;
    REQUIRE(b.get(VehicleKind::Crane, {at.x, 0.02f, at.z - 15}, -1.5707963f));
    CHECK(b.g.driven()->ball != kNoObject);
    b.run(2, {0, 0, false, false, {0, 0, 1}});
    CHECK(b.d.missing(s) == 0);
    CHECK(b.g.reel() > 10);
    for (int i = 0; i < 6; ++i) { DriveInput in{0, 0, false, false, {0, 0, 1}}; in.swing = true; b.run(2.6f, in); }
    std::printf("  the guard house lost %d of %d\n", b.d.missing(s), b.d.sites()[size_t(s)].planned);
    CHECK(b.d.missing(s) > 8);
    CHECK(b.g.health(*b.g.driven()) > 0.8f);
    b.g.clear();
}

TEST_CASE("any vehicle can be had again and again, also after a crash") {
    using W = Garage::Where;
    const glm::vec3 street(104, 0.02f, 32);                  // the city gate
    Base b;
    auto fetch = [&](VehicleKind k, glm::vec3 feet) {
        const auto got = b.g.fetch(k, feet, -1.5707963f);
        REQUIRE(got);
        b.run(0.05f);
        REQUIRE(b.g.enter(got->frame));
        return got->where;
    };
    for (VehicleKind k : {VehicleKind::PoliceCar, VehicleKind::Ambulance, VehicleKind::FireTruck, VehicleKind::Bus, VehicleKind::Car}) {
        CAPTURE(vehicleModel(k).name);
        CHECK(fetch(k, street) == W::Here);
        b.run(1);
        const glm::vec3 was = b.at();
        b.run(2.5f, {1, 0});
        CHECK(glm::distance(was, b.at()) > 6);
        CHECK(b.g.health(*b.g.driven()) > 0.9f);
        b.run(20, {1, 0});                                   // on along the street and into whatever comes
        b.g.leave();
    }
    const size_t parked = b.g.vehicles().size();
    // Three B-2 in a row, each into the ground.
    for (int i = 0; i < 3; ++i) {
        CHECK(fetch(VehicleKind::Stealth, street) == W::Base);
        for (float t = 0; t < 12 && b.g.driven()->cruise <= 0; t += 0.25f) b.run(0.25f, {1, 0, false, false, to(0, 0.1f)});
        CHECK(b.g.driven()->cruise > 0);                     // the rest of the runway is long enough
        CHECK(b.at().x < -40);
        b.run(2, {1, 0, false, false, to(0, 0.4f)});
        CHECK(b.g.health(*b.g.driven()) == 1);
        for (float t = 0; t < 8 && b.g.driven(); t += 0.25f) b.run(0.25f, {1, 0, false, false, to(0, -1.5f)});
        b.g.leave();
    }
    CHECK(b.g.vehicles().size() <= parked + 3);
    CHECK(fetch(VehicleKind::Airliner, street) == W::Airport);
    b.g.leave();
    CHECK(fetch(VehicleKind::Jet, {520, 0.02f, -170}) == W::Airport);     // for somebody who is there already
    b.g.leave();
}

TEST_CASE("a plane finds another place when its runway is gone") {
    using W = Garage::Where;
    Base b;
    auto where = [&] {
        const auto got = b.g.fetch(VehicleKind::Stealth, {104, 0, 32}, 0);
        REQUIRE(got);
        b.run(0.05f);
        REQUIRE(b.g.enter(got->frame));
        return got->where;
    };
    // Wrecks and rubble are swept off.
    for (float z : {-481.0f, -459.0f}) for (int i = 0; i < 6; ++i) {
        ObjectDesc o;
        o.size = glm::vec3(2);
        o.at.pos = {-200.0f + 25.0f * static_cast<float>(i), 1.1f, z};
        REQUIRE(b.p.add(o) != kNoObject);
    }
    b.run(0.5f);
    CHECK(where() == W::Base);
    b.g.leave();
    // A concrete wall that stands fast is not: then it is the other airfield, and after that the air.
    auto block = [&](glm::vec3 at) { ObjectDesc o; o.size = {4, 4, 20}; o.dynamic = false; o.at.pos = at; REQUIRE(b.p.add(o) != kNoObject); };
    block({-120, 2, -481});
    block({-120, 2, -459});
    b.run(0.1f);
    CHECK(where() == W::Airport);
    b.g.leave();
    block({560, 2, -232});
    b.run(0.1f);
    CHECK(where() == W::Air);
    b.g.launch();
    b.run(5, {1, 0, false, false, to(0, 0.0f)});
    CHECK(b.g.driven()->cruise > 40);                        // it flies on
    CHECK(b.at().y > 100);
    CHECK(b.g.health(*b.g.driven()) == 1);
}
