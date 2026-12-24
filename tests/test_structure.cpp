#include "destruction/patterns.h"
#include "structure/frame.h"
#include <doctest.h>

using namespace fr;

TEST_CASE("break patterns fill the whole part and every cell is a closed solid") {
    float worst = 0;
    for (int m = 0; m < kMaterialCount; ++m)
        for (glm::vec3 size : {glm::vec3(1), glm::vec3(3, 0.3f, 0.3f), glm::vec3(0.02f, 1, 1)})
            for (uint32_t seed = 0; seed < 3; ++seed) {
                const Cut c = chooseCut(static_cast<MaterialId>(m), ShapeKind::Box, size, seed);
                float v = 0;
                for (const Cell& k : c.pattern->cells) {
                    v += k.volume;
                    glm::vec3 area(0);           // the outward areas of a closed solid cancel out
                    for (auto& f : k.faces)
                        for (size_t i = 1; i + 1 < f.size(); ++i)
                            area += glm::cross(k.points[size_t(f[i])] - k.points[size_t(f[0])], k.points[size_t(f[i + 1])] - k.points[size_t(f[0])]);
                    worst = std::max(worst, glm::length(area));
                    for (auto& nb : k.neighbours) CHECK(nb.cell < static_cast<int>(c.pattern->cells.size()));
                }
                CHECK(v == doctest::Approx(1).epsilon(0.002));
                // Turning the pattern gives back the part's own size.
                const glm::vec3 t = glm::abs(c.turn * c.size);
                CHECK(glm::distance(t, size) < 1e-4f);
            }
    CHECK(worst < 1e-3f);
}

TEST_CASE("round things break into round pieces") {
    Physics world;                               // a rock is measured by the physics
    struct Thing { const char* name; ShapeKind shape; glm::vec3 size; };
    for (const Thing& t : {Thing{"ball", ShapeKind::Sphere, glm::vec3(0.8f)}, {"column", ShapeKind::Cylinder, {0.4f, 2.0f, 0.4f}}, {"drum", ShapeKind::Barrel, {0.6f, 0.9f, 0.6f}},
                           {"wheel", ShapeKind::Cylinder, {0.66f, 0.22f, 0.66f}}, {"rock", ShapeKind::Rock, {0.8f, 0.7f, 0.9f}}})
        for (int m = 0; m < kMaterialCount; ++m)
            for (uint32_t seed = 0; seed < 2; ++seed) {
                const std::string what = std::string(t.name) + " of " + material(static_cast<MaterialId>(m)).name;
                CAPTURE(what);
                const Cut c = chooseCut(static_cast<MaterialId>(m), t.shape, t.size, seed);
                CHECK(glm::distance(glm::abs(c.turn * c.size), t.size) < 1e-4f);
                float v = 0, out = 0, parts = 0, whole = 0;
                for (const Cell& k : c.pattern->cells) {
                    v += k.volume * t.size.x * t.size.y * t.size.z;
                    for (glm::vec3 q : k.points) {
                        const glm::vec3 p = c.turn * ((k.center + q) * c.size) / t.size;      // in a 1 m cube, along the thing's own axes
                        out = std::max(out, t.shape == ShapeKind::Sphere ? glm::length(p) : t.shape == ShapeKind::Rock ? 0 : glm::length(glm::vec2(p.x, p.z)));
                    }
                    if (!k.pieces) continue;                                  // broken again, a piece still fills its own shape
                    whole += k.volume;
                    for (const Cell& again : k.pieces->cells) parts += again.volume;
                }
                CHECK(c.pattern->cells.size() >= 3);
                CHECK(v == doctest::Approx(shapeVolume(t.shape, t.size)).epsilon(0.04));
                CHECK(out < 0.52f);
                CHECK(parts == doctest::Approx(whole).epsilon(0.01));
            }
}

static FrameJoint joint(int a, int b, glm::dvec3 at, glm::dvec3 n) {
    FrameJoint j;
    j.a = a; j.b = b; j.at = at; j.n = n;
    j.u = glm::normalize(std::abs(n.y) > 0.5 ? glm::dvec3(1, 0, 0) : glm::dvec3(0, 1, 0));
    j.v = glm::cross(j.n, j.u);
    j.pull = 1e9; j.slide = 4e8; j.twist = 1e7; j.bendU = j.bendV = 1e7;
    return j;
}

TEST_CASE("a cantilever matches the hand calculation") {
    // Ground, then four 1 m blocks of 1,000 N reaching out sideways.
    Frame f;
    f.nodes.push_back({{0, 0, 0}, {0, 0, 0}, true});
    for (int i = 1; i <= 4; ++i) f.nodes.push_back({{i, 0, 0}, {0, -1000, 0}, false});
    for (int i = 0; i < 4; ++i) f.joints.push_back(joint(i, i + 1, {i + 0.5, 0, 0}, {1, 0, 0}));
    f.prepare();
    REQUIRE(f.solve());
    f.readForces();
    CHECK(f.groundReaction().y == doctest::Approx(4000));
    CHECK(glm::length(f.joints[0].force) == doctest::Approx(4000));                         // all the weight in shear
    CHECK(glm::length(f.joints[0].moment) == doctest::Approx(1000 * (0.5 + 1.5 + 2.5 + 3.5)));  // weight times lever
    CHECK(glm::length(f.joints[3].moment) == doctest::Approx(500));
}

TEST_CASE("a table shares its load, and loses balance on the side of a missing leg") {
    Frame f;
    f.nodes.push_back({{0, 0, 0}, {0, 0, 0}, true});
    f.nodes.push_back({{0, 1, 0}, {0, -4000, 0}, false});
    for (double x : {-1.0, 1.0}) for (double z : {-1.0, 1.0}) f.joints.push_back(joint(0, 1, {x, 0.5, z}, {0, 1, 0}));
    f.prepare();
    REQUIRE(f.solve());
    f.readForces();
    for (auto& j : f.joints) CHECK(j.force.x == doctest::Approx(-1000));                    // pushed together
    f.joints.pop_back();
    f.prepare();
    REQUIRE(f.solve());
    f.readForces();
    CHECK(f.groundReaction().y == doctest::Approx(4000));
    CHECK(std::abs(f.joints[0].force.x) < std::abs(f.joints[1].force.x));                   // the diagonal leg is relieved
}
