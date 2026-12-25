// Stairs, rooms, lifts and furniture.
#include "game/district.h"
#include "player/player.h"
#include <algorithm>
#include <cstdio>
#include <doctest.h>
#include <map>

using namespace fr;

namespace {
struct Town {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Town() { city.build(); }
    ~Town() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { city.step(); p.step(); d.step(); } }
    int site(std::string_view name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
};

// Walks to a spot. Returns how close it got.
float walk(Town& t, Player& me, glm::vec2 to, float seconds = 8) {
    float left = 1e9f;
    for (int i = 0; i < seconds * 60; ++i) {
        const glm::vec3 at = me.feet(1);
        const glm::vec2 v = to - glm::vec2(at.x, at.z);
        left = glm::length(v);
        if (left < 0.12f) break;
        MoveInput in;
        in.move = glm::vec2(v.x, -v.y) / std::max(left, 0.3f);           // yaw 0: forward is -z
        me.step(in);
        t.run(1.01f / 60);
    }
    return left;
}
}

TEST_CASE("buildings with rooms stand still, and so does what is in them") {
    Town t;
    std::map<ObjectId, glm::vec3> loose;
    for (ObjectId i = 0; i < t.p.objects().size(); ++i) if (const std::string_view n = t.p.objects()[i].desc.name; n == "Desk" || n == "Screen" || n == "Table" || n == "Bed" || n == "Pillow" || n == "Sofa" || n == "Shelf" || n == "Chair" || n == "Plant" || n == "Counter" || n == "Cabinet") loose[i] = t.p.objects()[i].curr.pos;
    t.run(0.05f);
    for (size_t i = 0; i < t.d.sites().size(); ++i) if (const auto& s = t.d.sites()[i]; !s.small && s.worst > 0.8f) {
        std::printf("  at first %s: %d of %d, %.2f\n", s.name.c_str(), s.standing, s.planned, double(s.worst));
        std::vector<std::pair<float, ObjectId>> v;
        for (ObjectId k = 0; k < t.p.objects().size(); ++k) if (t.d.siteOf(k) == static_cast<int>(i)) v.push_back({-t.d.load(k), k});
        std::sort(v.begin(), v.end());
        for (int n = 0; n < 6; ++n) { const Object& o = t.p.objects()[v[size_t(n)].second]; std::printf("    %s at %.1f %.1f %.1f: %.2f\n", o.desc.name, double(o.curr.pos.x - s.centre.x), double(o.curr.pos.y), double(o.curr.pos.z - s.centre.z), double(-v[size_t(n)].first)); }
    }
    t.p.settle(false);
    t.run(6);
    int shifted = 0;
    for (auto& [i, at] : loose) if (const Object* o = t.p.get(i); !o || glm::distance(o->curr.pos, at) > 0.1f) { if (++shifted < 8) std::printf("  %s at %.1f %.1f %.1f moved\n", t.p.objects()[i].desc.name, double(at.x), double(at.y), double(at.z)); }
    std::printf("  %zu pieces of furniture, %d shifted; %d parts standing, %zu objects\n", loose.size(), shifted, t.d.standing(), t.p.objects().size());
    CHECK(shifted == 0);
    for (size_t i = 0; i < t.d.sites().size(); ++i) {
        const auto& s = t.d.sites()[i];
        if (s.small) continue;
        CHECK_MESSAGE(s.standing == s.planned, s.name);
        CHECK_MESSAGE(s.worst < 0.80f, s.name);
        if (s.worst >= 0.75f || s.standing != s.planned) {
            std::printf("  %s: %d of %d, load %.2f\n", s.name.c_str(), s.standing, s.planned, double(s.worst));
            int n = 0;
            for (ObjectId k = 0; k < t.p.objects().size() && n < 6; ++k) if (t.d.siteOf(k) == static_cast<int>(i) && t.d.load(k) > s.worst - 0.03f) { const Object& o = t.p.objects()[k]; ++n; std::printf("    %s at %.1f %.1f %.1f: %.2f\n", o.desc.name, double(o.curr.pos.x - s.centre.x), double(o.curr.pos.y), double(o.curr.pos.z - s.centre.z), double(t.d.load(k))); }
        }
    }
}

TEST_CASE("the stairs of an office block can be climbed from the door to the top floor") {
    Town t;
    Player me(t.p);
    const int b = t.site("Police station");
    const glm::vec3 c = t.d.sites()[size_t(b)].centre;                       // 3 by 2 bays of 5 m, its front faces -z
    auto at = [&](float x, float z) { return glm::vec2(c.x + x, c.z + z); };
    me.teleport({c.x, 0.2f, c.z - 6.4f}, 0);
    CHECK(walk(t, me, at(0, -2.5f)) < 0.2f);                                 // in through the front door
    me.teleport({c.x - 7, 0.2f, c.z + 1.6f}, 0);
    for (int f = 0; f < 2; ++f) {
        const bool odd = f % 2;
        const float foot = odd ? 2.0f : -7.0f, head = odd ? -2.0f : -3.0f;   // where this flight starts and ends along x
        walk(t, me, at(foot, 1.6f), 4);
        walk(t, me, at(foot, 3.6f), 4);
        const float left = walk(t, me, at(head, 3.6f), 6);
        std::printf("  flight %d: at %.1f, %.1f, height %.2f\n", f, double(me.feet(1).x - c.x), double(me.feet(1).z - c.z), double(me.feet(1).y));
        CHECK(left < 0.3f);
        walk(t, me, at(head, 1.6f), 4);
        CHECK(me.feet(1).y > 3.3f * float(f + 1) + 0.05f);
    }
}

TEST_CASE("lifts go up and round, and not when their tower has come down") {
    Town t;
    for (const char* name : {"Meridian tower", "Grand hotel", "Crown building", "Twin towers", "High-rise site"}) {
        const int b = t.site(name);
        ObjectId door = kNoObject;
        for (ObjectId i = 0; i < t.p.objects().size(); ++i) if (t.d.siteOf(i) == b && std::string_view(t.p.objects()[i].desc.name) == "Lift" && (door == kNoObject || t.p.objects()[i].curr.pos.y < t.p.objects()[door].curr.pos.y)) door = i;
        REQUIRE_MESSAGE(door != kNoObject, name);
        Player me(t.p);
        int rides = 0;
        float top = 0;
        ObjectId now = door;
        for (; rides < 12; ++rides) {
            REQUIRE(t.city.hint(now));
            t.city.use(now);
            const auto to = t.city.takeRide();
            REQUIRE(to);
            me.teleport(*to, 0);
            for (int i = 0; i < 60; ++i) { me.step({}); t.run(1.01f / 60); }
            CHECK_MESSAGE(std::abs(me.feet(1).y - to->y) < 0.4f, name, " at ", to->y);         // there is a floor to stand on
            top = std::max(top, me.feet(1).y);
            const auto hit = t.p.raycast(me.eye(1) - glm::vec3(0, 0.4f, 0), {0, 0, 1}, 3);     // and the door is right behind
            REQUIRE(hit);
            now = hit->object;
            if (me.feet(1).y < 1) break;
        }
        std::printf("  %s: %d stops, up to %.0f m\n", name, rides + 1, double(top));
        CHECK(top > 25);
    }
    const int b = t.site("Grand hotel");
    ObjectId door = kNoObject;
    for (ObjectId i = 0; i < t.p.objects().size(); ++i) if (t.d.siteOf(i) == b && std::string_view(t.p.objects()[i].desc.name) == "Lift" && t.p.objects()[i].curr.pos.y < 4) door = i;
    const glm::vec3 c = t.d.sites()[size_t(b)].centre;
    for (float x : {-9.0f, -3.0f, 3.0f, 9.0f}) t.d.explode(c + glm::vec3(x, 1, 0), 40);
    t.run(5);
    CHECK((!t.city.hint(door) || t.city.use(door) == "The lift goes nowhere any more"));
}

TEST_CASE("the buttons beside a lift go one floor at a time, and every floor of a tower is furnished") {
    Town t;
    for (const char* name : {"Meridian tower", "Grand hotel", "Crown building", "Twin towers"}) {
        const int b = t.site(name);
        const auto& s = t.d.sites()[size_t(b)];
        auto button = [&](const char* which, float y) {
            for (ObjectId i = 0; i < t.p.objects().size(); ++i) if (const Object& o = t.p.objects()[i]; o.alive && t.d.siteOf(i) == b && std::string_view(o.desc.name) == which && std::abs(o.curr.pos.y - y - 1.3f) < 0.4f) return i;
            return kNoObject;
        };
        Player me(t.p);
        float y = 0.15f;
        int floors = 1;
        for (;; ++floors) {
            int things = 0;
            for (const Object& o : t.p.objects()) if (o.alive && o.curr.pos.y > y - 0.1f && o.curr.pos.y < y + 2 && o.curr.pos.x > s.lo.x && o.curr.pos.x < s.hi.x && o.curr.pos.z > s.lo.y && o.curr.pos.z < s.hi.y)
                for (const char* n : {"Desk", "Table", "Bed", "Sofa", "Shelf", "Chair", "Counter", "Cabinet"}) things += std::string_view(o.desc.name) == n;
            const ObjectId up = button("Lift up", y);
            REQUIRE_MESSAGE(up != kNoObject, name, " at ", y);
            t.city.use(up);
            const auto to = t.city.takeRide();
            REQUIRE(to);
            if (to->y < y + 1) break;                                    // the roof: nothing above it, and nothing to sit on
            CHECK_MESSAGE(things >= (floors == 1 ? 1 : 4), name, " floor ", floors, ": ", things);
            y = to->y - 0.05f;
            me.teleport(*to, 0);
            for (int i = 0; i < 40; ++i) { me.step({}); t.run(1.01f / 60); }
            CHECK(std::abs(me.feet(1).y - to->y) < 0.4f);
            y = me.feet(1).y;
        }
        const ObjectId down = button("Lift down", y);
        REQUIRE(down != kNoObject);
        t.city.use(down);
        const auto to = t.city.takeRide();
        REQUIRE(to);
        CHECK(to->y < y - 3);
        std::printf("  %s: %d floors with the roof\n", name, floors);
    }
}

TEST_CASE("the first flight of stairs works in every kind of building") {
    Town t;
    const struct { const char* name; float front; glm::vec2 before, foot, head; float up; } all[] = {
        {"Factory", 1, {-5.6f, 1.4f}, {-5.6f, 2.9f}, {-2.5f, 2.9f}, 3.1f},
        {"Police station", 1, {-7.0f, 1.6f}, {-7.0f, 3.6f}, {-3.0f, 3.6f}, 3.3f},
        {"Hospital", -1, {-14.5f, 5.0f}, {-14.5f, 7.3f}, {-9.6f, 7.3f}, 3.4f},
        {"School", -1, {-16.0f, 1.8f}, {-16.0f, 4.0f}, {-11.5f, 4.0f}, 3.4f},
        {"Mill flats", 1, {0.45f, 1.9f}, {0.45f, 3.6f}, {3.5f, 3.6f}, 2.8f},
        {"North flats", -1, {0.45f, 1.9f}, {0.45f, 3.6f}, {3.5f, 3.6f}, 2.8f},
        {"Shops", -1, {-1.9f, 1.6f}, {-1.9f, 3.0f}, {1.8f, 3.0f}, 3.2f}};
    for (const auto& s : all) {
        Player me(t.p);
        const glm::vec3 c = t.d.sites()[size_t(t.site(s.name))].centre;
        auto at = [&](glm::vec2 v) { return glm::vec2(c.x + v.x, c.z + v.y * s.front); };
        me.teleport({at(s.before).x, 0.2f, at(s.before).y}, 0);
        walk(t, me, at(s.foot), 4);
        const float left = walk(t, me, at(s.head), 7);
        std::printf("  %s: %.2f m up, %.2f m short\n", s.name, double(me.feet(1).y), double(left));
        CHECK_MESSAGE(me.feet(1).y > s.up, s.name);
    }
}
