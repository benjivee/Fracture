#include "game/building.h"
#include <chrono>
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Site {
    Physics p;
    Destruction d{p};
    Building b;
    double slowest = 0;
    Site() { build(); }
    void build() {
        d.clear();
        p.clear();
        ObjectDesc g;
        g.name = "Ground";
        g.size = {80, 1, 80};
        g.mat = MaterialId::Stone;
        g.dynamic = false;
        g.at.pos = {0, -0.5f, 0};
        p.add(g);
        b = buildTwoStorey(d, {0, 0, 0});
    }
    void run(float seconds) {
        for (int i = 0; i < static_cast<int>(seconds * 60); ++i) {
            const auto t = std::chrono::steady_clock::now();
            p.step();
            d.step();
            slowest = std::max(slowest, std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t).count());
        }
    }
    int standing(const std::vector<ObjectId>& ids) const { int n = 0; for (ObjectId i : ids) n += d.isStanding(i); return n; }
    int columnsUp() const { int n = 0; for (auto& s : b.columns) for (auto& r : s) for (ObjectId i : r) n += d.isStanding(i); return n; }
    int beamsUp() const { int n = 0; for (int s = 0; s < 2; ++s) { for (auto& r : b.beamsX[s]) for (ObjectId i : r) n += d.isStanding(i); for (auto& r : b.beamsZ[s]) for (ObjectId i : r) n += d.isStanding(i); } return n; }
    int floorsUp() const { int n = 0; for (auto& s : b.floors) for (auto& r : s) for (ObjectId i : r) n += d.isStanding(i); return n; }
    void report(const char* what) {
        std::printf("  %-28s columns %d/18 beams %d/24 floors %d/8 bricks %d/%zu panes %d/%zu | worst %.2f standing %d moving %d slowest step %.1f ms\n", what, columnsUp(), beamsUp(), floorsUp(),
                    standing(b.bricks), b.bricks.size(), standing(b.panes), b.panes.size(), static_cast<double>(d.worstLoad()), d.standing(), p.movingCount(), slowest);
    }
};
}

TEST_CASE("the building stands still and the ground carries its weight") {
    Site s;
    s.report("built");
    CHECK(s.d.groundReaction().y == doctest::Approx(s.d.standingWeight()).epsilon(0.01));
    const int before = s.d.standing();
    s.run(600);
    s.report("after ten minutes");
    CHECK(s.d.standing() == before);
    CHECK(s.d.worstLoad() < 0.7f);
    CHECK(s.p.movingCount() == 0);
}
TEST_CASE("losing one beam leaves the building standing") {
    Site s;
    s.d.remove(s.b.beamsX[0][0][1]);
    s.run(10);
    s.report("one inside beam gone");
    CHECK(s.columnsUp() == 18);
    CHECK(s.floorsUp() == 8);
    CHECK(s.beamsUp() == 23);
}
TEST_CASE("walls can carry a corner that lost its column") {
    Site s;
    s.d.remove(s.b.columns[0][0][0]);
    s.run(5);
    s.report("corner column gone");
    CHECK(s.d.isStanding(s.b.floors[0][0][0]));
}
TEST_CASE("losing two neighbouring columns and the walls under them drops that side only") {
    Site s;
    for (auto* list : {&s.b.bricks, &s.b.panes})
        for (ObjectId i : *list) {
            const glm::vec3 q = s.p.get(i)->curr.pos;
            if (q.y < 2.9f && ((q.x < -3.8f) || (q.x < 0 && q.z < -3.8f))) s.d.remove(i);
        }
    s.run(3);
    CHECK(s.floorsUp() == 8);
    s.d.remove(s.b.columns[0][0][0]);
    s.d.remove(s.b.columns[0][0][1]);
    s.run(12);
    s.report("two columns gone");
    CHECK_FALSE(s.d.isStanding(s.b.floors[0][0][0]));
    CHECK(s.columnsUp() < 16);                       // the roof corner may stay up: a column on the next slab still holds it
    CHECK(s.d.isStanding(s.b.floors[0][1][1]));
    CHECK(s.d.isStanding(s.b.floors[1][1][1]));
    CHECK(s.d.isStanding(s.b.columns[1][2][2]));
}
TEST_CASE("losing one side's ground columns brings that side down") {
    Site s;
    for (int k = 0; k < 3; ++k) s.d.remove(s.b.columns[0][2][k]);
    s.run(12);
    s.report("+x ground columns gone");
    CHECK_FALSE(s.d.isStanding(s.b.floors[0][1][0]));
    CHECK_FALSE(s.d.isStanding(s.b.floors[1][1][1]));
    float t = 12;
    for (; t < 60 && s.p.movingCount() >= 30; t += 2) s.run(2);      // it comes down bit by bit, and then lies still
    std::printf("  still after %.0f s\n", static_cast<double>(t));
    CHECK(s.p.movingCount() < 30);
}
TEST_CASE("explosives, and an exact rebuild afterwards") {
    Site s;
    const double weight = s.d.standingWeight();
    const float worst = s.d.worstLoad();
    const int parts = s.d.standing();
    s.d.explode({2, 1.2f, 2}, 3);
    s.run(12);
    s.report("3 kg inside");
    CHECK(s.d.standing() < parts);
    s.build();
    CHECK(s.d.standing() == parts);
    CHECK(s.d.standingWeight() == doctest::Approx(weight));
    CHECK(s.d.worstLoad() == worst);
}
TEST_CASE("a hammer blow breaks each kind of part") {
    for (int kind = 0; kind < 4; ++kind) {
        Site s;
        const ObjectId id = kind == 0 ? s.b.panes[0] : kind == 1 ? s.b.bricks[0] : kind == 2 ? s.b.columns[0][0][0] : s.b.floors[1][0][0];
        const glm::vec3 at = s.p.get(id)->curr.pos;
        const char* name = s.p.get(id)->desc.name;
        int blows = 0;
        bool broke = false;
        for (; blows < 8 && !broke; ++blows) { broke = s.d.hit(id, at, {0, 0, 1}, 3800, 3.5f); s.run(0.5f); }
        std::printf("  %s breaks after %d blow(s), %d parts stand\n", name, blows, s.d.standing());
        CHECK(broke);
        CHECK(blows <= 4);
    }
}
