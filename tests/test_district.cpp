#include "game/district.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct World {
    Physics p;
    Destruction d{p};
    District k{p, d};
    double slowest = 0, total = 0;
    World() { k.build(); }
    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const auto t = std::chrono::steady_clock::now();
            k.step();
            p.step();
            d.step();
            const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count();
            slowest = std::max(slowest, ms);
            total += ms;
        }
    }
    float top(int site) const {                              // how high anything of this building still reaches
        float y = 0;
        for (ObjectId i = 0; i < p.objects().size(); ++i) if (p.objects()[i].alive && d.siteOf(i) == site) y = std::max(y, p.objects()[i].curr.pos.y);
        return y;
    }
    int site(const char* name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
    const Destruction::Site& operator[](const char* name) const { return d.sites()[size_t(site(name))]; }
    void report(const char* what) {
        std::printf("  %s: %d moving, slowest step %.1f ms, all steps %.0f ms\n", what, p.movingCount(), slowest, total);
        for (auto& s : d.sites()) if (s.planned && !s.small) std::printf("    %-14s %3d of %3d whole, load %.2f\n", s.name.c_str(), s.planned - d.missing(site(s.name.c_str())), s.planned, static_cast<double>(s.worst));
        slowest = total = 0;
    }
};
}

TEST_CASE("the district stands still") {
    World w;
    w.report("built");
    std::printf("    %zu objects\n", w.p.objects().size());
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (w.p.objects()[i].alive && w.d.load(i) > 0.7f) { const Object& o = w.p.objects()[i]; std::printf("    %s at %.1f %.1f %.1f load %.2f\n", o.desc.name, double(o.curr.pos.x), double(o.curr.pos.y), double(o.curr.pos.z), double(w.d.load(i))); }
    w.run(60);
    w.report("after a minute");
    for (auto& s : w.d.sites()) if (s.name != "Cars" && s.name != "Furniture" && s.name != "Boats" && s.name != "Service vehicles" && s.name != "Army trucks" && s.name != "Train") { CHECK_MESSAGE(s.standing == s.planned, s.name); CHECK_MESSAGE(s.worst < 0.8f, s.name); }
    CHECK(w.p.movingCount() == 0);
    // Nothing starts inside something else: waking it all up changes nothing.
    w.p.settle(false);
    w.run(20);
    w.report("woken up");
    for (auto& s : w.d.sites()) if (s.name != "Cars" && s.name != "Furniture" && s.name != "Boats" && s.name != "Service vehicles" && s.name != "Army trucks" && s.name != "Train") CHECK(s.standing == s.planned);
}
TEST_CASE("each district building comes down when its base is blown out, and can be repaired") {
    for (const char* name : {"Factory", "Warehouse", "Workshop", "Chimney", "Water tower"}) {
        World w;
        const int s = w.site(name);
        const glm::vec3 c = w[name].centre;
        const float dx = std::string(name) == "Chimney" || std::string(name) == "Water tower" ? 1.4f : 4.0f;
        for (float x : {-dx, dx}) w.d.explode(c + glm::vec3(x, 1.0f, -1.2f), 4);
        w.run(12);
        w.report(name);
        CHECK(w.d.missing(s) > w[name].planned / 4);
        int n = 0;
        for (; n < 6000 && w.d.repair(s, c, 3); ++n) if (n % 4 == 0) w.run(1 / 30.0f);
        w.run(10);
        std::printf("    repaired in %d turns, %d still missing\n", n, w.d.missing(s));
        w.report("repaired");
        CHECK(w.d.missing(s) == 0);
        CHECK(w[name].worst < 1.0f);                         // rubble left on a floor may still press on it
    }
}
TEST_CASE("the crane knocks the gatehouse down, and the machines answer their buttons") {
    World w;
    ObjectId crane = kNoObject, door = kNoObject, belt = kNoObject;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (const char* h = w.k.hint(i)) {
        const std::string t = h;
        if (t.find("crane") != std::string::npos) crane = i;
        if (t.find("door") != std::string::npos && door == kNoObject) door = i;
        if (t.find("belt") != std::string::npos) belt = i;
    }
    REQUIRE(crane != kNoObject); REQUIRE(door != kNoObject); REQUIRE(belt != kNoObject);
    const glm::vec3 shut = w.p.get(door)->curr.pos;
    w.k.use(crane); w.k.use(door); w.k.use(belt);
    int moved = 0;
    std::vector<std::pair<ObjectId, glm::vec3>> cargo;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) { const Object& o = w.p.objects()[i]; if (o.alive && o.desc.dynamic && glm::distance(o.curr.pos, glm::vec3(76, 1.4f, 4)) < 8) cargo.push_back({i, o.curr.pos}); }
    w.run(12);
    for (auto& [i, at] : cargo) if (const Object* o = w.p.get(i); !o || glm::distance(o->curr.pos, at) > 2) ++moved;
    std::printf("  belt moved %d of %zu, door moved %.2f m\n", moved, cargo.size(), static_cast<double>(glm::distance(shut, w.p.get(door)->curr.pos)));
    const int once = w.d.missing(w.site("Old gatehouse"));
    w.k.use(crane);
    w.run(12);
    w.k.use(crane);
    w.run(12);
    w.report("crane");
    CHECK(once > 5);
    CHECK(w.d.missing(w.site("Old gatehouse")) >= 10);
    CHECK(moved >= 5);
}
TEST_CASE("fuel drums set each other off") {
    World w;
    std::vector<ObjectId> fuel;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (w.p.objects()[i].alive && w.p.objects()[i].desc.blast > 0 && w.p.objects()[i].curr.pos.z < 14 && w.p.objects()[i].curr.pos.x > 60 && w.p.objects()[i].curr.pos.x < 90) fuel.push_back(i);
    REQUIRE(fuel.size() == 8);
    w.d.hit(fuel[0], w.p.get(fuel[0])->curr.pos, {1, 0, 0}, 3800, 1);
    w.run(4);
    int left = 0;
    for (ObjectId i : fuel) if (const Object* o = w.p.get(i); o && o->desc.blast > 0) ++left;
    CHECK(left == 0);
    w.report("fuel");
}
struct Blow { const char* name; std::vector<glm::vec3> at; float kg; };
static void knockDown(std::initializer_list<Blow> blows) {
    for (const Blow& b : blows) {
        World w;
        const int s = w.site(b.name);
        REQUIRE(s >= 0);
        const glm::vec3 c = w[b.name].centre;
        for (glm::vec3 at : b.at) w.d.explode(c + at, b.kg);
        w.run(3);
        const int early = w.d.missing(s);
        w.run(12);
        std::printf("  now %.1f m high\n", static_cast<double>(w.top(s)));
        std::printf("  %-15s lost %d of %d after 3 s, %d after 15 s | %d moving, slowest step %.1f ms, mean %.2f ms, load %.2f\n", b.name, early, w[b.name].planned, w.d.missing(s), w.p.movingCount(), w.slowest, w.total / 900, static_cast<double>(w[b.name].worst));
        CHECK(w.d.missing(s) > w[b.name].planned / 8);
        w.slowest = w.total = 0;
        int n = 0;
        for (; n < 9000 && w.d.repair(s, c, 3); ++n) if (n % 4 == 0) w.run(1 / 30.0f);
        w.run(10);
        std::printf("    repaired in %d turns, %d still missing, load %.2f, slowest step %.1f ms\n", n, w.d.missing(s), static_cast<double>(w[b.name].worst), w.slowest);
        for (int i = 0; i < 200 && w.d.repair(s, c, 3); ++i) {}   // rubble that was still sliding may have knocked off a pane again
        CHECK(w.d.missing(s) == 0);
    }
}
TEST_CASE("each city building comes down when its base is blown out, and can be repaired") {
    knockDown({{"Skyline tower", {{-7, 1, -7}, {-2, 1, -7}, {-7, 1, 0}}, 8}, {"Harbour tower", {{-5, 1, -5}, {0, 1, -5}, {-5, 1, 1}}, 8}, {"Bank", {{-6, 1, -6}, {-2, 1, -6}}, 6},
                          {"Mill flats", {{-6, 1, -2}, {-2, 1, -2}}, 6}, {"Shops", {{-12, 1, -1}, {-6, 1, -1}}, 5}, {"Parking garage", {{-10, 1, -6}, {-5, 1, -6}}, 6}, {"City hall", {{-3, 1, -7}, {3, 1, -7}}, 5},
                          {"Clock tower", {{-1, 1, -1}}, 6}, {"Petrol station", {{-2, 1, 4}}, 2}, {"Footbridge", {{0, 1, -5}}, 4}, {"House 1", {{-2, 1, 0}, {2, 1, 0}}, 4}, {"Building site", {{-7, 1, -5}, {-2, 1, -5}}, 6}});
}
TEST_CASE("the towers of downtown come down when their base is blown out, and can be repaired") {
    knockDown({{"Meridian tower", {{-7, 1.5f, -7}, {0, 1.5f, -7}, {-7, 1.5f, 0}}, 12}, {"Twin towers", {{-15, 1.5f, -5}, {-11, 1.5f, -5}, {-15, 1.5f, 0}}, 10}, {"Crown building", {{-6, 1.5f, -6}, {0, 1.5f, -6}, {-6, 1.5f, 0}}, 12}, {"Grand hotel", {{-11, 1.5f, -5}, {-6, 1.5f, -5}}, 10}});
}
TEST_CASE("the public buildings of downtown come down when their base is blown out, and can be repaired") {
    knockDown({{"Hospital", {{-14, 1, -5}, {-9, 1, -5}, {-14, 1, 0}}, 7}, {"School", {{-14, 1, -4}, {-9, 1, -4}}, 6}, {"Police station", {{-6, 1, -4}, {-2, 1, -4}}, 6}, {"Fire station", {{-6, 1, -4}, {-1, 1, -3}}, 6}, {"Shopping mall", {{-16, 1, -8}, {-10, 1, -8}}, 6},
               {"Cinema", {{-5, 1, -4}, {5, 1, -4}}, 6}, {"Train station", {{-12, 1, -5}, {-6, 1, 5}}, 5}, {"Stadium", {{0, 1, 16}, {8, 1, 16}}, 6}, {"High-rise site", {{-5, 1, -5}, {0, 1, -5}}, 6}, {"Tower crane", {{-0.8f, 1, -0.8f}}, 6}});
}
TEST_CASE("one small charge does not bring down a whole city building") {
    struct Blow { const char* name; glm::vec3 at; };
    for (const Blow& b : {Blow{"Shops", {-15, 1, -3}}, Blow{"Bank", {-6, 1, 6}}, Blow{"Skyline tower", {-7, 1, -7}}, Blow{"Park flats", {-9, 1, -3}}, Blow{"Parking garage", {-12, 1, -7}}}) {
        World w;
        const int s = w.site(b.name);
        w.d.explode(w[b.name].centre + b.at, 2);
        w.run(15);
        std::printf("  %.1f m high", static_cast<double>(w.top(s)));
        std::printf("  %-15s lost %d of %d, load %.2f, slowest step %.1f ms\n", b.name, w.d.missing(s), w[b.name].planned, static_cast<double>(w[b.name].worst), w.slowest);
        CHECK(w.d.missing(s) > 0);
        CHECK(w.d.missing(s) < w[b.name].planned * 9 / 10);      // flats lean on each other, so they lose the most
    }
}
TEST_CASE("a tower blown off its foundation does not stay standing on its own legs") {
    World w;
    const int s = w.site("Skyline tower");
    const float before = w.top(s);
    for (float z : {7.6f, 0.0f}) for (float x : {5.0f, 0.5f, -5.0f}) w.d.explode(w["Skyline tower"].centre + glm::vec3(x, 1.3f, z), 4);
    for (int i = 0; i < 9; ++i) { w.run(5); std::printf("  after %d s: load %.2f, %d stand, %.1f m high, %d missing, %d moving, slowest %.1f ms, mean %.2f\n", i * 5 + 5, static_cast<double>(w["Skyline tower"].worst), w["Skyline tower"].standing, static_cast<double>(w.top(s)), w.d.missing(s), w.p.movingCount(), w.slowest, w.total / 300); w.slowest = w.total = 0; }
    CHECK(w.top(s) < before * 0.85f);                        // blocks of storeys may lie on a heap of 10 m
    CHECK(w["Skyline tower"].standing < 200);
}
TEST_CASE("the tallest tower falls over instead of sinking into its own rubble") {
    World w;
    const int s = w.site("Meridian tower");
    const glm::vec3 c = w["Meridian tower"].centre;
    const float before = w.top(s);
    CHECK(before > 140);
    for (glm::vec3 at : {glm::vec3(-7, 1.5f, -7), glm::vec3(0, 1.5f, -7), glm::vec3(-7, 1.5f, 0)}) w.d.explode(c + at, 12);
    for (int i = 0; i < 11; ++i) { w.run(5); std::printf("  after %d s %.0f m high\n", (i + 1) * 5, double(w.top(s))); }
    float far = 0;                                           // how far from its foot parts of it have come down
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (const Object& o = w.p.objects()[i]; o.alive && w.d.siteOf(i) == s) far = std::max(far, glm::length(glm::vec2(o.curr.pos.x - c.x, o.curr.pos.z - c.z)));
    std::printf("  %.1f m high, reaches %.0f m from its foot, slowest step %.1f ms, mean %.2f ms\n", static_cast<double>(w.top(s)), static_cast<double>(far), w.slowest, w.total / 3300);
    CHECK(w.top(s) < before * 0.5f);     // it leans for a while first: how long depends on every other thing in the world
    CHECK(far > 40);
}
TEST_CASE("what breaks can be heard: noises come with the right material, and quiet stays quiet") {
    World w;
    w.d.takeNoises();
    w.run(2);
    const auto quiet = w.d.takeNoises();
    for (const auto& q : quiet) std::printf("  a noise at %.1f %.1f %.1f, size %.2f kind %d\n", double(q.at.x), double(q.at.y), double(q.at.z), double(q.size), int(q.kind));
    CHECK(quiet.empty());                                    // nothing happens, nothing sounds
    const int s = w.site("Workshop");
    std::map<MaterialId, int> broken;
    int knocks = 0, seen = 0;
    for (ObjectId i = 0; i < w.p.objects().size() && seen < 3; ++i) if (w.d.siteOf(i) == s && w.p.objects()[i].desc.mat == MaterialId::Glass) { ++seen; w.d.hit(i, w.p.objects()[i].curr.pos, {0, 0, 1}, 4000); }
    w.d.explode(w["Workshop"].centre + glm::vec3(0, 1.5f, 0), 6);
    for (int i = 0; i < 120; ++i) { w.run(1 / 60.0f); for (const Noise& n : w.d.takeNoises()) { n.kind == Noise::Break ? ++broken[n.mat] : ++knocks; CHECK(n.size >= 0); } }
    CHECK(broken[MaterialId::Glass] >= seen);
    CHECK(broken[MaterialId::Brick] + broken[MaterialId::Concrete] + broken[MaterialId::Wood] > 5);
    CHECK(knocks > 10);
}
