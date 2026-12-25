// Replays: what is shown again has to be what happened.
#include "game/district.h"
#include "game/film.h"
#include "game/recorder.h"
#include <algorithm>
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
    s.run(66);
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
    const int early = s.r.best()->lost;
    s.city.build();
    s.run(0.5f);
    const int small = s.r.best()->lost;                      // more, if the last of the shops was still coming down when the world was built again
    CHECK(small >= early);
    CHECK(small < 400);                                      // the shops alone: the rebuild itself is no collapse
    s.r.takeNews();
    s.run(3);
    CHECK(s.r.best()->lost == small);
    s.x.start(Disasters::Kind::Meteor, s.d.sites()[size_t(s.site("Skyline tower"))].centre, {188, 1, 32});
    s.run(20);
    std::printf("  first %d parts, then %d in %.1f s from %d, middle %.0f %.0f %.0f\n", small, s.r.best()->lost, double(s.r.best()->seconds()), s.r.best()->from, double(s.r.best()->middle.x), double(s.r.best()->middle.y), double(s.r.best()->middle.z));
    CHECK(s.r.best()->lost > small);
    CHECK(s.r.takeNews());
    CHECK(s.r.best()->seconds() < 60);
}

TEST_CASE("the biggest collapse is kept from what set it off until it lies still") {
    Film s;
    s.run(20);
    const int b = s.site("Skyline tower");
    const auto& site = s.d.sites()[size_t(b)];
    const glm::vec2 mid = (site.lo + site.hi) * 0.5f;
    const uint32_t steps = 30 * 40;
    s.r.cues.push_back({Cue::Flash, 0, 0, true, {mid.x, 1, mid.y}});       // as the game does with every blast
    for (glm::vec2 c : {glm::vec2(-4, 0), {4, 0}, {0, -4}, {0, 4}, {0, 0}}) s.d.explode({mid.x + c.x, 1.5f, mid.y + c.y}, 12);
    s.run(float(steps) / 30);
    REQUIRE(s.r.best());
    const auto& clip = *s.r.best();
    int most = 0, last = 0;
    size_t blast = clip.ticks.size();
    for (size_t i = 0; i < clip.ticks.size(); ++i) {
        most = std::max(most, int(clip.ticks[i]->poses.size()));
        for (const Cue& c : clip.ticks[i]->cues) if (c.kind == Cue::Flash) blast = std::min(blast, i);
        if (i && clip.ticks[i]->lost > clip.ticks[i - 1]->lost) last = int(i);
    }
    std::printf("  %d parts lost of %d gone, %.1f s, starts %.1f s before the blast, last break %.1f s before the end, %d moving at most and %zu at the end\n", clip.lost, s.d.missing(b), double(clip.seconds()), double(int(blast) - clip.from) / 30,
                double(int(clip.ticks.size()) - last) / 30, most, clip.ticks.back()->poses.size());
    CHECK(blast < clip.ticks.size());
    CHECK(clip.from < int(blast));
    CHECK(int(blast) - clip.from < 5 * 30);
    CHECK(clip.lost > s.d.missing(b) * 9 / 10);
    CHECK(int(clip.ticks.size()) - last >= 2 * 30);
}

TEST_CASE("a recording keeps everything from start to stop, longer than a minute and through a rebuild") {
    Film s;
    s.run(3);
    CHECK(!s.r.taping());
    const auto before = s.p.objects();
    s.r.startTape();
    CHECK(s.r.taping());
    s.run(2);
    s.d.explode(s.d.sites()[size_t(s.site("Shops"))].centre, 30);
    s.run(50);
    const auto fallen = s.p.objects();
    const size_t half = size_t(s.r.tapeSeconds() * 30 + 0.5f);
    s.run(20);
    const float full = s.r.tapeFull();
    s.city.build();
    s.run(2);
    s.d.explode(s.d.sites()[size_t(s.site("Bank"))].centre, 30);
    s.run(8);
    s.r.stopTape();
    CHECK(!s.r.taping());
    REQUIRE(s.r.tapes().size() == 1);
    const auto clip = s.r.tapes()[0];
    std::printf("  %.1f s, %.1f%% full before the rebuild, %zu places to look\n", double(clip->seconds()), double(full * 100), clip->focus.size());
    CHECK(std::abs(clip->seconds() - 82) < 0.2f);
    CHECK(clip->from == 0);
    CHECK(full < 0.15f);
    Playback play(clip);
    CHECK(differences(play.world().objects, before) == 0);
    play.go(float(half - 1));
    CHECK(differences(play.world().objects, fallen, 0.05f) < 5);
    play.go(play.end());
    CHECK(differences(play.world().objects, s.p.objects()) == 0);
    play.go(float(half - 1));                                // and back over the rebuild
    CHECK(differences(play.world().objects, fallen, 0.05f) < 5);
    // The camera looks at the shops first and at the bank at the end.
    auto near = [&](size_t second, const char* name) { const glm::vec3 c = s.d.sites()[size_t(s.site(name))].centre; return glm::distance(glm::vec2(clip->focus[second].x, clip->focus[second].z), glm::vec2(c.x, c.z)) < 20; };      // or at what the bank takes along
    CHECK(near(4, "Shops"));
    std::printf("  at the end it looks at %.0f %.0f\n", double(clip->focus[76].x), double(clip->focus[76].z));
    CHECK(near(76, "Bank"));
    // Saved and opened again, it shows the same.
    const auto bytes = toBytes(*clip);
    if (const char* to = std::getenv("FILM_OUT")) if (std::FILE* out = std::fopen(to, "wb")) { std::fwrite(bytes.data(), 1, bytes.size(), out); std::fclose(out); }
    const auto again = fromBytes(bytes);
    REQUIRE(again);
    std::printf("  saved in %.2f MB\n", double(bytes.size()) / 1e6);
    CHECK(again->ticks.size() == clip->ticks.size());
    CHECK(again->focus.size() == clip->focus.size());
    Playback other(again);
    for (float t : {0.0f, float(half) * 0.3f, float(half - 1), play.end()}) {
        play.go(t);
        other.go(t);
        CHECK(differences(play.world().objects, other.world().objects, 0.01f) == 0);
        CHECK(other.tick().vehicles->size() == play.tick().vehicles->size());
        CHECK(other.tick().cues.size() == play.tick().cues.size());
    }
    CHECK(!fromBytes({}));
    CHECK(!fromBytes({bytes.begin(), bytes.begin() + long(bytes.size() / 2)}));         // cut off halfway
    auto odd = bytes;
    for (size_t i = 100; i < odd.size(); i += odd.size() / 97) odd[i] ^= 0x55;
    fromBytes(odd);                                          // damaged: whatever comes out, it must not crash
    // Only the newest are kept.
    for (int i = 0; i < 4; ++i) { s.r.startTape(); s.run(1); s.r.stopTape(); }
    CHECK(s.r.tapes().size() == Recorder::kTapes);
    CHECK(s.r.tapes().back()->name == "Recording 5");
}
