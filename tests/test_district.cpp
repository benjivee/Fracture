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
    int site(const char* name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
    const Destruction::Site& operator[](const char* name) const { return d.sites()[size_t(site(name))]; }
    void report(const char* what) {
        std::printf("  %s: %d moving, slowest step %.1f ms, all steps %.0f ms\n", what, p.movingCount(), slowest, total);
        for (auto& s : d.sites()) if (s.planned) std::printf("    %-14s %3d of %3d whole, load %.2f\n", s.name.c_str(), s.planned - d.missing(site(s.name.c_str())), s.planned, static_cast<double>(s.worst));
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
    for (auto& s : w.d.sites()) { CHECK(s.standing == s.planned); CHECK(s.worst < 0.8f); }
    CHECK(w.p.movingCount() == 0);
    // Nothing starts inside something else: waking it all up changes nothing.
    w.p.settle(false);
    w.run(20);
    w.report("woken up");
    for (auto& s : w.d.sites()) CHECK(s.standing == s.planned);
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
    CHECK(w.d.missing(w.site("Old gatehouse")) > 12);
    CHECK(moved >= 5);
}
TEST_CASE("fuel drums set each other off") {
    World w;
    std::vector<ObjectId> fuel;
    for (ObjectId i = 0; i < w.p.objects().size(); ++i) if (w.p.objects()[i].alive && w.p.objects()[i].desc.blast > 0 && w.p.objects()[i].curr.pos.z < 14 && w.p.objects()[i].curr.pos.x > 60) fuel.push_back(i);
    REQUIRE(fuel.size() == 8);
    w.d.hit(fuel[0], w.p.get(fuel[0])->curr.pos, {1, 0, 0}, 3800, 1);
    w.run(4);
    int left = 0;
    for (ObjectId i : fuel) if (const Object* o = w.p.get(i); o && o->desc.blast > 0) ++left;
    CHECK(left == 0);
    w.report("fuel");
}
