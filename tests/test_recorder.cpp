// Replays: what is shown again has to be what happened.
#include "game/district.h"
#include "game/recorder.h"
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Film {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Garage g{p, d};
    Disasters x{p, d, f};
    Recorder r;
    Film() { city.build(); }
    ~Film() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { x.step(); city.step(); p.step(); d.step(); f.step(); r.step(p, d, f, g, x, {}); } }
    int site(std::string_view n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
};
// Everything in one world is in the other, in the same place.
int differences(const std::vector<Object>& a, const std::vector<Object>& b, float slack = 0.02f) {
    int n = 0;
    for (size_t i = 0; i < std::max(a.size(), b.size()); ++i) {
        const bool x = i < a.size() && a[i].alive, y = i < b.size() && b[i].alive;
        if (x != y) ++n;
        else if (x) n += glm::distance(a[i].curr.pos, b[i].curr.pos) > slack || std::abs(glm::dot(a[i].curr.rot, b[i].curr.rot)) < 0.9995f || a[i].desc.size != b[i].desc.size || a[i].desc.cell != b[i].desc.cell;
    }
    return n;
}
}

TEST_CASE("a replay ends exactly where the world is, and starts where it was") {
    Film s;
    const std::vector<Object> before = s.p.objects();
    s.run(1);
    CHECK(!s.r.best());
    const int b = s.site("Shops");
    s.d.explode(s.d.sites()[size_t(b)].centre, 30);
    s.run(9);
    CHECK(s.d.missing(b) > 40);
    const auto clip = s.r.last();
    REQUIRE(clip);
    std::printf("  %zu records, %.1f MB, %d parts lost, starts at %d, middle %.1f %.1f %.1f, spread %.1f\n", clip->ticks.size(), double(s.r.bytes()) / 1e6, clip->lost, clip->from, double(clip->middle.x), double(clip->middle.y), double(clip->middle.z), double(clip->spread));
    CHECK(glm::distance(glm::vec2(clip->middle.x, clip->middle.z), glm::vec2(s.d.sites()[size_t(b)].centre.x, s.d.sites()[size_t(b)].centre.z)) < 15);
    Playback play(clip);
    CHECK(differences(play.world().objects, before, 0.1f) < 30);
    play.go(play.end());
    CHECK(differences(play.world().objects, s.p.objects()) == 0);
    // Back and forth ends at the same place.
    play.go(100);
    const auto middle = play.world().objects;
    play.go(20);
    for (float t = 20; t < 100; t += 0.37f) play.go(t);
    play.go(100);
    CHECK(differences(play.world().objects, middle) == 0);
}

TEST_CASE("the recording forgets what is long ago, and still matches") {
    Film s;
    const int b = s.site("Shops");
    s.d.explode(s.d.sites()[size_t(b)].centre, 30);
    s.run(36);
    const auto clip = s.r.last();
    REQUIRE(clip);
    CHECK(clip->ticks.size() <= size_t(Recorder::kLongest));
    CHECK(s.r.bytes() <= Recorder::kMostBytes);
    Playback play(clip);
    play.go(play.end());
    CHECK(differences(play.world().objects, s.p.objects()) == 0);
}

TEST_CASE("the biggest collapse is kept, also after a rebuild, until a bigger one comes") {
    Film s;
    auto fell = [&](const char* name, float kg) { s.d.explode(s.d.sites()[size_t(s.site(name))].centre, kg); s.run(20); };
    s.run(0.5f);
    fell("Shops", 6);
    REQUIRE(s.r.best());
    CHECK(s.r.takeNews());
    CHECK(!s.r.takeNews());
    const int small = s.r.best()->lost;
    s.city.build();
    s.run(0.5f);
    CHECK(s.r.best()->lost == small);
    s.x.start(Disasters::Kind::Meteor, s.d.sites()[size_t(s.site("Skyline tower"))].centre, {188, 1, 32});
    s.run(20);
    std::printf("  first %d parts, then %d in %.1f s from %d, middle %.0f %.0f %.0f\n", small, s.r.best()->lost, double(s.r.best()->seconds()), s.r.best()->from, double(s.r.best()->middle.x), double(s.r.best()->middle.y), double(s.r.best()->middle.z));
    CHECK(s.r.best()->lost > small);
    CHECK(s.r.takeNews());
    CHECK(s.r.best()->seconds() < 20);
}
