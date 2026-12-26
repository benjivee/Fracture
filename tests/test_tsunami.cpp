// The tsunami: the sea draws back, the wave comes over Harbor Bay and East City, breaks things, and drains away.
#include "game/district.h"
#include "game/film.h"
#include "game/slides.h"
#include "game/water.h"
#include <cstdio>
#include <doctest.h>

using namespace fr;

namespace {
struct Bay {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Water w{p, f};
    Slides s{p, d};
    Bay() { city.build(); for (auto& q : city.pools()) w.add(q); w.flows = {&s.lake, &s.bay}; s.reset(city.dam()); }
    ~Bay() { d.clear(); }
    void step() { city.step(); s.step(); w.step(); p.step(); d.step(); f.step(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) step(); }
    int lost(const std::vector<int>& before, auto&& there) const { const auto now = d.missing(); int n = 0; for (size_t i = 0; i < now.size(); ++i) if (there(d.sites()[i])) n += now[i] - before[i]; return n; }
};
}

TEST_CASE("a tsunami draws the sea back, floods the harbour and East City, and drains away") {
    Bay b;
    const auto before = b.d.missing();
    b.run(0.5f);
    const glm::vec3 basin{219, -1.7f, 220}, quay{230, 0.1f, 140}, seafront{520, 0.1f, 135}, inland{306, 0.1f, 50}, village{200, 0.1f, -260};
    CHECK_FALSE(b.s.surging());
    CHECK(b.w.level(basin) == doctest::Approx(Slides::kSea));
    CHECK_FALSE(b.w.level(quay));
    std::printf("%s\n", b.s.surge().c_str());
    CHECK(b.s.surging());
    CHECK(b.s.surge() == "The wave is already here");
    float low = 0, first[3]{}, high[3]{}, far = 0;
    int moving = 0;
    for (float t = 0.5f; t < Slides::kOver + 1; t += 0.5f) {
        b.run(0.5f);
        if (t < 13) low = std::min(low, b.w.level({219, -9, 220}).value_or(0));
        int k = 0;
        for (glm::vec3 q : {quay, seafront, inland}) {
            const float deep = b.s.bay.depth({q.x, q.z});
            if (deep > 0.4f && first[k] == 0) first[k] = t;
            high[k] = std::max(high[k], deep);
            ++k;
        }
        far = std::max(far, b.s.bay.depth({village.x, village.z}));
        moving = std::max(moving, b.p.movingCount());
    }
    auto harbour = [](const auto& q) { return q.centre.z > 90 && q.centre.x > 96 && q.centre.x < 342; };
    auto east = [](const auto& q) { return q.centre.x > 342 && q.centre.z > 0; };
    auto away = [](const auto& q) { return q.centre.z < -100; };
    std::printf("  sea down to %.1f; quay %.0f s %.1f m, seafront %.0f s %.1f m, downtown %.0f s %.1f m; lost: harbour %d, East City %d, far away %d; at most %d moving\n",
        double(low), double(first[0]), double(high[0]), double(first[1]), double(high[1]), double(first[2]), double(high[2]), b.lost(before, harbour), b.lost(before, east), b.lost(before, away), moving);
    CHECK(low < -3);
    CHECK(first[0] > 12);                                    // time to run
    CHECK(first[0] < 30);
    CHECK(first[2] > first[0]);
    for (float h : high) { CHECK(h > 1.5f); CHECK(h < 16); }
    CHECK(far == 0);
    CHECK(b.lost(before, harbour) > 150);
    CHECK(b.lost(before, east) > 500);
    CHECK(b.lost(before, away) < 20);
    CHECK_FALSE(b.s.surging());                              // and it is over
    CHECK(b.w.level(basin) == doctest::Approx(Slides::kSea));
    CHECK_FALSE(b.w.level(quay));
    // It can come again, be stopped, and be swept away by a rebuild.
    b.s.surge();
    b.run(21);
    b.s.calm();
    b.run(15);
    CHECK_FALSE(b.s.surging());
    b.s.surge();
    b.run(1);
    b.s.reset(b.city.dam());
    CHECK_FALSE(b.s.surging());
    CHECK(b.w.level(basin) == doctest::Approx(Slides::kSea));
}

TEST_CASE("a recording shows the wave again, also after saving, and nothing of it before and after") {
    Bay b;
    Garage g(b.p, b.d);
    Disasters x(b.p, b.d, b.f);
    Recorder r;
    auto run = [&](float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { b.step(); r.step(b.p, b.d, b.f, g, x, {}, &b.s); } };
    run(0.5f);
    r.startTape();
    run(1);
    b.s.surge();
    run(22);
    const auto water = b.s.bay.pack();
    b.s.reset(b.city.dam());
    run(1);
    r.stopTape();
    REQUIRE(r.tapes().size() == 1);
    const auto clip = r.tapes()[0];
    const auto bytes = toBytes(*clip);
    const auto again = fromBytes(bytes);
    REQUIRE(again);
    REQUIRE(again->ticks.size() == clip->ticks.size());
    std::printf("  %zu ticks saved in %.2f MB\n", clip->ticks.size(), double(bytes.size()) / 1e6);
    CHECK_FALSE(again->ticks.front()->sheets[1]);
    CHECK_FALSE(again->ticks.back()->sheets[1]);
    const std::vector<uint8_t>* last = nullptr;
    int bad = 0;
    for (size_t i = 0; i < clip->ticks.size(); ++i) {
        const auto &a = clip->ticks[i]->sheets[1], &c = again->ticks[i]->sheets[1];
        if (bool(a) != bool(c)) { ++bad; continue; }
        if (!a) continue;
        bad += *a != *c;
        last = c.get();
    }
    CHECK(bad == 0);
    REQUIRE(last);
    int differs = 0;
    for (size_t i = 0; i < water.size(); ++i) differs += std::abs(int((*last)[i]) - int(water[i])) > 12;
    CHECK(differs < 400);
}
