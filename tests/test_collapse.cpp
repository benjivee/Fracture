// How buildings give way: they warn, sag and lean before they fall, break up on the way down, and blasts run on.
#include "game/district.h"
#include <algorithm>
#include <cstdio>
#include <doctest.h>
#include <set>
using namespace fr;

namespace {
struct City {
    Physics p;
    Destruction d{p};
    District k{p, d};
    City() { k.build(); }
    ~City() { d.clear(); }
    void step(int n = 1) { while (n-- > 0) { k.step(); p.step(); d.step(); } }
    int site(const char* name) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == name) return static_cast<int>(i); return -1; }
    std::vector<ObjectId> parts(int s) const { std::vector<ObjectId> l; for (ObjectId i = 0; i < p.objects().size(); ++i) if (p.objects()[i].alive && d.siteOf(i) == s) l.push_back(i); return l; }
    float top(int s) const { float y = 0; for (ObjectId i : parts(s)) y = std::max(y, p.objects()[i].curr.pos.y); return y; }
    int biggest(int s) const {                               // parts in the largest piece that is on its way
        size_t n = 0;
        std::set<uint32_t> seen;
        for (ObjectId i : parts(s)) if (const Object& o = p.objects()[i]; o.desc.dynamic && o.shared && seen.insert(o.body.GetIndex()).second) n = std::max(n, p.bodyMembers(i).size());
        return static_cast<int>(n);
    }
};
}

TEST_CASE("a building sags before it falls, and stands straight again after a rebuild") {
    City c;
    const int s = c.site("Parking garage");
    REQUIRE(s >= 0);
    c.step(60);
    const std::vector<ObjectId> own = c.parts(s);
    std::vector<glm::vec3> was;
    for (ObjectId i : own) was.push_back(c.p.objects()[i].curr.pos);
    for (size_t i = 0; i < own.size(); ++i) CHECK(glm::distance(c.p.objects()[own[i]].curr.pos, was[i]) < 0.01f);       // whole ones keep still
    const glm::vec3 foot{c.d.sites()[size_t(s)].centre.x, 1, c.d.sites()[size_t(s)].centre.z};
    for (glm::vec2 k : {glm::vec2(-7, -7), glm::vec2(-2, -7), glm::vec2(-7, 0)}) c.d.explode(foot + glm::vec3(k.x, 0, k.y), 8);
    const int before = c.d.sites()[size_t(s)].standing;
    float sag = 0;
    int warned = 0;
    for (int i = 0; i < 1200; ++i) {
        c.step();
        if (c.d.sites()[size_t(s)].standing > before * 7 / 10) {
            ++warned;
            for (size_t n = 0; n < own.size(); ++n) if (c.d.isStanding(own[n])) sag = std::max(sag, was[n].y - c.p.objects()[own[n]].curr.pos.y);
        }
    }
    std::printf("  it held for %.1f s, sank by %.2f m, %d of %d parts still stand\n", warned / 60.0, static_cast<double>(sag), c.d.sites()[size_t(s)].standing, before);
    CHECK(warned > 20);
    CHECK(sag > 0.05f);
    CHECK(sag < 1.0f);
    CHECK(c.d.sites()[size_t(s)].standing < before * 6 / 10);
    c.d.clear();
    c.k.build();
    c.step(10);
    CHECK(c.d.missing(c.site("Parking garage")) == 0);
}

TEST_CASE("a tower that has lost its feet comes down, and in pieces") {
    City c;
    const int s = c.site("Skyline tower");
    REQUIRE(s >= 0);
    const float high = c.top(s);
    const glm::vec3 foot{c.d.sites()[size_t(s)].centre.x, 1, c.d.sites()[size_t(s)].centre.z};
    for (glm::vec2 k : {glm::vec2(-7, -7), glm::vec2(-2, -7), glm::vec2(-7, 0)}) c.d.explode(foot + glm::vec3(k.x, 0, k.y), 8);
    int first = 0;
    for (int t = 0; t < 22 && c.top(s) > high * 0.4f; ++t) { c.step(30); first = std::max(first, c.biggest(s)); }
    c.step(120);
    std::printf("  %.0f m high before, %.0f m after, the largest piece had %d parts and now %d\n", static_cast<double>(high), static_cast<double>(c.top(s)), first, c.biggest(s));
    CHECK(c.top(s) < high * 0.45f);
    CHECK(c.biggest(s) < first / 2);
}

TEST_CASE("a blast wave bursts windows far away, and later than near ones") {
    City c;
    const int s = c.site("Skyline tower");
    const glm::vec3 at = c.d.sites()[size_t(s)].centre * glm::vec3(1, 0, 1) + glm::vec3(0, 1, 30);
    std::vector<std::pair<float, ObjectId>> panes;
    for (ObjectId i = 0; i < c.p.objects().size(); ++i) if (const Object& o = c.p.objects()[i]; o.alive && o.desc.structural && o.desc.mat == MaterialId::Glass) if (const float d = glm::distance(o.curr.pos, at); d < 200) panes.push_back({d, i});
    auto whole = [&](float from, float to) { int n = 0; for (auto [d, i] : panes) if (d >= from && d < to) { const Object* o = c.p.get(i); n += o && c.d.isStanding(i); } return n; };
    const int near = whole(0, 30), middle = whole(30, 48), far = whole(80, 200);
    REQUIRE(near + middle > 20);
    c.d.explode(at, 8);
    c.step(6);                                               // a tenth of a second: the wave has come 19 metres
    const int early = whole(30, 48);
    c.step(40);
    std::printf("  panes within 30 m: %d of %d whole, up to 48 m: %d of %d, beyond 80 m: %d of %d\n", whole(0, 30), near, whole(30, 48), middle, whole(80, 200), far);
    CHECK(early == middle);
    CHECK(whole(30, 48) < middle);
    CHECK(whole(80, 200) == far);
}
