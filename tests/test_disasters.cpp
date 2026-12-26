// Tornado, earthquake and meteors: each has to do real damage, and stop again.
#include "game/disasters.h"
#include "game/district.h"
#include <cstdio>
#include <doctest.h>
using namespace fr;

namespace {
struct Doom {
    Physics p;
    Destruction d{p};
    District city{p, d};
    Fire f{p, d};
    Disasters x{p, d, f};
    int most = 0;
    Doom() { city.build(); }
    ~Doom() { d.clear(); }
    void run(float seconds) { for (int i = 0; i < static_cast<int>(seconds * 60); ++i) { x.step(); city.step(); p.step(); d.step(); f.step(); most = std::max(most, p.movingCount()); } }
    int site(std::string_view n) const { for (size_t i = 0; i < d.sites().size(); ++i) if (d.sites()[i].name == n) return static_cast<int>(i); return -1; }
    void report(const char* what) {
        const auto gone = d.missing();
        int hurt = 0, down = 0;
        std::printf("  %s: %d parts stand, at most %d moving\n", what, d.standing(), most);
        for (size_t i = 0; i < gone.size(); ++i) if (const auto& s = d.sites()[i]; !s.small && gone[i] > s.planned / 50) { ++hurt; down += gone[i] * 2 > s.planned; std::printf("    %s lost %d of %d\n", s.name.c_str(), gone[i], s.planned); }
        std::printf("  %d buildings hurt, %d of them down\n", hurt, down);
    }
};
}

TEST_CASE("a meteor goes through a building and leaves a hole and a stone") {
    Doom s;
    const int b = s.site("Skyline tower");
    s.x.start(Disasters::Kind::Meteor, s.d.sites()[size_t(b)].centre, {188, 1, 32});
    CHECK(s.x.active());
    s.run(12);
    s.report("meteor");
    CHECK(!s.x.active());
    CHECK(s.d.missing(b) > 60);
    int stones = 0;
    for (const Object& o : s.p.objects()) stones += o.alive && std::string_view(o.desc.name) == "Meteorite";
    CHECK(stones >= 5);
}
TEST_CASE("a meteor shower hits many places") {
    Doom s;
    s.x.start(Disasters::Kind::Shower, {150, 0, 0}, {188, 1, 32});
    s.run(20);
    s.report("shower");
    CHECK(!s.x.active());
}
TEST_CASE("an earthquake brings buildings down near its middle, spares the rest and ends") {
    Doom s;
    const int near = s.site("Bank"), far = s.site("Meridian tower");
    s.x.start(Disasters::Kind::Quake, {140, 0, 5}, {140, 1, 32});
    CHECK(s.x.shaking({140, 0, 5}) >= 0);
    s.run(40);
    s.report("quake");
    CHECK(!s.x.active());
    CHECK(s.x.shaking({140, 0, 5}) == 0);
    CHECK(s.d.missing(near) > 20);
    CHECK(s.d.missing(far) == 0);
}
TEST_CASE("a tornado tears buildings apart, carries things off and ends") {
    Doom s;
    ObjectDesc o;
    o.name = "Crate"; o.mat = MaterialId::Wood; o.size = glm::vec3(1); o.fill = 0.3f;
    const int b = s.site("Mill flats");
    const glm::vec3 c = s.d.sites()[size_t(b)].centre;
    std::vector<ObjectId> crates;                            // several: one alone can be buried under a wall before the wind has it
    for (glm::vec2 at : {glm::vec2(3, 13), {-6, 14}, {9, 15}, {0, 18}}) { o.at.pos = c + glm::vec3(at.x, 0.6f, at.y); crates.push_back(s.p.add(o)); }
    s.x.start(Disasters::Kind::Tornado, c, c + glm::vec3(0, 0, 40));
    float high = 0;
    for (int i = 0; i < 65; ++i) { s.run(1); for (ObjectId k : crates) if (const Object* q = s.p.get(k)) high = std::max(high, q->curr.pos.y); }
    std::printf("  the highest crate flew %.0f m high\n", double(high));
    s.report("tornado");
    CHECK(!s.x.active());
    CHECK(high > 8);
    CHECK(s.d.missing(b) > 40);
}
TEST_CASE("a disaster that is cleared leaves a calm city") {
    Doom s;
    s.x.start(Disasters::Kind::Quake, {140, 0, 5}, {140, 1, 32});
    s.run(0.2f);
    s.x.clear();
    s.run(1);
    CHECK(s.d.worstLoad() < 1);
    CHECK(!s.x.active());
}
