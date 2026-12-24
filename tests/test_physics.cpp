#include "game/yard.h"
#include "tools/grabber.h"
#include "tools/spawner.h"
#include <doctest.h>

using namespace fr;

namespace {
void ground(Physics& p) {
    ObjectDesc d;
    d.size = {100, 1, 100};
    d.dynamic = false;
    d.at.pos = {0, -0.5f, 0};
    p.add(d);
}
void fixedBox(Physics& p, glm::vec3 at, glm::vec3 size) {
    ObjectDesc d;
    d.size = size;
    d.dynamic = false;
    d.at.pos = at;
    p.add(d);
}
ObjectId drop(Physics& p, MaterialId m, glm::vec3 at, glm::vec3 size = glm::vec3(1), ShapeKind k = ShapeKind::Box) {
    ObjectDesc d;
    d.shape = k;
    d.size = size;
    d.mat = m;
    d.at.pos = at;
    return p.add(d);
}
Grabber::Aim aimAt(const Player& pl, glm::vec3 target) {
    const glm::vec3 e = pl.eye(1);
    return {e, glm::normalize(target - e), e};
}
} // namespace

TEST_CASE("mass comes from real density and volume") {
    Physics p;
    CHECK(p.get(drop(p, MaterialId::Steel, {0, 5, 0}))->mass == doctest::Approx(7850));
    CHECK(p.get(drop(p, MaterialId::Wood, {5, 5, 0}))->mass == doctest::Approx(500));
    const Object* ball = p.get(drop(p, MaterialId::Rubber, {9, 5, 0}, glm::vec3(1), ShapeKind::Sphere));
    CHECK(ball->mass == doctest::Approx(1200 * 0.5236f).epsilon(0.001));
}

TEST_CASE("falling matches the textbook, whatever the mass") {
    Physics p;
    const ObjectId a = drop(p, MaterialId::Steel, {0, 50, 0}), b = drop(p, MaterialId::Wood, {5, 50, 0});
    for (int i = 0; i < 60; ++i) p.step();
    const float fa = 50 - p.get(a)->curr.pos.y, fb = 50 - p.get(b)->curr.pos.y;
    CHECK(fa == doctest::Approx(4.905f).epsilon(0.03));
    CHECK(fa == doctest::Approx(fb).epsilon(0.001));
}

TEST_CASE("rubber bounces and concrete does not") {
    auto bounce = [](MaterialId m) {
        Physics p;
        ground(p);
        const ObjectId id = drop(p, m, {0, 3, 0}, glm::vec3(0.5f), ShapeKind::Sphere);
        bool hit = false;
        float top = 0;
        for (int i = 0; i < 180; ++i) {
            p.step();
            const float y = p.get(id)->curr.pos.y;
            if (y < 0.3f) hit = true;
            if (hit) top = std::max(top, y);
        }
        return top;
    };
    CHECK(bounce(MaterialId::Rubber) > 1.2f);
    CHECK(bounce(MaterialId::Concrete) < 0.4f);
}

TEST_CASE("friction decides sliding") {
    auto slide = [](float scale) {
        Physics p;
        ground(p);
        const ObjectId id = drop(p, MaterialId::Wood, {0, 0.26f, 0}, glm::vec3(0.5f));
        p.apply({9.81f, 1, scale, 1});
        p.bodies().SetLinearVelocity(p.get(id)->body, {5, 0, 0});
        for (int i = 0; i < 240; ++i) p.step();
        return p.get(id)->curr.pos.x;
    };
    CHECK(slide(1.0f) < 4.0f);
    CHECK(slide(0.05f) > 9.0f);
}

TEST_CASE("a stack of boxes stands still") {
    Physics p;
    ground(p);
    std::vector<ObjectId> s;
    for (int i = 0; i < 6; ++i) s.push_back(drop(p, MaterialId::Wood, {0, 0.25f + 0.501f * static_cast<float>(i), 0}, glm::vec3(0.5f)));
    for (int i = 0; i < 600; ++i) p.step();
    for (int i = 0; i < 6; ++i) {
        const glm::vec3 q = p.get(s[i])->curr.pos;
        CHECK(std::abs(q.x) < 0.02f);
        CHECK(q.y == doctest::Approx(0.25f + 0.5f * static_cast<float>(i)).epsilon(0.02));
    }
}

TEST_CASE("the player walks, sprints, crouches and jumps") {
    Physics p;
    ground(p);
    Player pl(p);
    pl.teleport({0, 0.05f, 0}, 0);
    for (int i = 0; i < 30; ++i) { pl.step({}); p.step(); }
    CHECK(pl.onGround());
    MoveInput in;
    in.move = {0, 1};
    for (int i = 0; i < 120; ++i) { pl.step(in); p.step(); }
    CHECK(pl.velocity().z == doctest::Approx(-3.8f).epsilon(0.05));
    in.sprint = true;
    for (int i = 0; i < 60; ++i) { pl.step(in); p.step(); }
    CHECK(pl.velocity().z == doctest::Approx(-6.8f).epsilon(0.05));
    in = {};
    in.jump = true;
    float top = 0;
    for (int i = 0; i < 90; ++i) { pl.step(in); p.step(); top = std::max(top, pl.feet(1).y); }
    CHECK(top == doctest::Approx(1.05f).epsilon(0.12));
    in = {};
    in.crouch = true;
    pl.step(in);
    CHECK(pl.crouching());
}

TEST_CASE("the player cannot stand up under a low ceiling") {
    Physics p;
    ground(p);
    fixedBox(p, {0, 1.6f, 0}, {4, 0.4f, 4});
    Player pl(p);
    pl.teleport({0, 0.02f, 4}, 0);
    MoveInput in;
    in.crouch = true;
    in.move = {0, 1};
    for (int i = 0; i < 125; ++i) { pl.step(in); p.step(); }
    REQUIRE(std::abs(pl.feet(1).z) < 1.5f);
    pl.step({});
    CHECK(pl.crouching());
}

TEST_CASE("the player climbs stairs and stops at walls") {
    Physics p;
    ground(p);
    for (int i = 0; i < 6; ++i) {
        const float h = 0.2f * static_cast<float>(i + 1);
        fixedBox(p, {0, h * 0.5f, -2 - 0.3f * static_cast<float>(i)}, {3, h, 0.3f});
    }
    fixedBox(p, {0, 0.6f, -5.5f}, {3, 1.2f, 4});
    fixedBox(p, {0, 2.7f, -6.0f}, {3, 3, 0.3f});
    Player pl(p);
    pl.teleport({0, 0.05f, 0}, 0);
    MoveInput in;
    in.move = {0, 1};
    for (int i = 0; i < 240; ++i) { pl.step(in); p.step(); }
    CHECK(pl.feet(1).y == doctest::Approx(1.2f).epsilon(0.05));
    CHECK(pl.feet(1).z > -5.9f);
}

TEST_CASE("the third person camera stays out of walls") {
    Physics p;
    ground(p);
    fixedBox(p, {0, 2, 1.2f}, {10, 4, 0.3f});
    Player pl(p);
    pl.teleport({0, 0, 0}, 0);
    pl.setView(Player::View::Behind);
    CHECK(pl.camera(1, 1.2f).pos.z < 1.0f);
    pl.teleport({0, 0, -10}, 0);
    CHECK(pl.camera(1, 1.2f).pos.z > -7.5f);
}

TEST_CASE("the grabber lifts, holds, moves and throws") {
    Physics p;
    ground(p);
    Player pl(p);
    pl.teleport({0, 0, 0}, 0);
    const ObjectId box = drop(p, MaterialId::Wood, {0, 0.25f, -2}, glm::vec3(0.5f)); // 62 kg
    p.step();
    Grabber g(p);
    REQUIRE(g.grab(aimAt(pl, {0, 0.3f, -2}), 0));
    const auto up = aimAt(pl, pl.eye(1) + glm::vec3(0, 0, -1));
    for (int i = 0; i < 120; ++i) { g.step(up, 0); p.step(); }
    CHECK(p.get(box)->curr.pos.y == doctest::Approx(pl.eye(1).y).epsilon(0.03));
    CHECK(p.get(box)->curr.pos.z < -1.0f);
    g.throwObject({0, 0, -1});
    CHECK(g.held() == kNoObject);
    for (int i = 0; i < 40; ++i) { g.step(up, 0); p.step(); }
    CHECK(p.get(box)->curr.pos.z < -4.5f);
}

TEST_CASE("third person picks up what the crosshair is on, within reach of the body") {
    Physics p;
    ground(p);
    Player pl(p);
    pl.teleport({0, 0, 0}, 0);
    pl.setView(Player::View::Behind);
    for (int i = 0; i < 60; ++i) { pl.step({}); p.step(); pl.update(Physics::kStep); }
    auto aim = [&] { const Camera c = pl.camera(1, 1.2f); return Grabber::Aim{c.pos, c.forward, pl.eye(1)}; };
    const Grabber::Aim now = aim();
    REQUIRE(glm::distance(now.origin, now.eye) > 2.0f);
    const float ahead = glm::dot(now.eye - now.origin, now.dir);
    const ObjectId far = drop(p, MaterialId::Wood, now.origin + now.dir * (ahead + 6.5f), glm::vec3(0.5f));
    Grabber g(p);
    CHECK_FALSE(g.grab(now, 0));
    p.remove(far);
    const ObjectId near = drop(p, MaterialId::Wood, now.origin + now.dir * (ahead + 2.5f), glm::vec3(0.5f));
    REQUIRE(g.grab(now, 0));
    CHECK(g.held() == near);
    for (int i = 0; i < 120; ++i) { pl.step({}); g.step(aim(), 0); p.step(); pl.update(Physics::kStep); }
    CHECK(g.held() == near);
    CHECK(p.get(near)->curr.pos.y == doctest::Approx(pl.eye(1).y).epsilon(0.05));
}

TEST_CASE("the grabber cannot lift what is too heavy, unless strength is raised") {
    Physics p;
    ground(p);
    Player pl(p);
    pl.teleport({0, 0, 0}, 0);
    const ObjectId box = drop(p, MaterialId::Steel, {0, 0.5f, -2.2f}); // 7,850 kg
    p.step();
    Grabber g(p);
    const auto aim = aimAt(pl, {0, 0.6f, -2.2f}), up = aimAt(pl, pl.eye(1) + glm::vec3(0, 0.3f, -1));
    REQUIRE(g.grab(aim, 0));
    for (int i = 0; i < 50; ++i) { g.step(up, 0); p.step(); }
    CHECK(p.get(box)->curr.pos.y < 0.55f);
    CHECK(g.straining());
    g.strength = 100;
    for (int i = 0; i < 120; ++i) { g.step(up, 0); p.step(); }
    CHECK(p.get(box)->curr.pos.y > 1.5f);
}

TEST_CASE("held objects can be rotated") {
    Physics p;
    ground(p);
    Player pl(p);
    pl.teleport({0, 0, 0}, 0);
    const ObjectId box = drop(p, MaterialId::Wood, {0, 0.25f, -2}, glm::vec3(0.4f));
    p.step();
    Grabber g(p);
    REQUIRE(g.grab(aimAt(pl, {0, 0.25f, -2}), 0));
    g.rotate(1.0f, 0, {1, 0, 0, 0});
    const auto up = aimAt(pl, pl.eye(1) + glm::vec3(0, 0, -1));
    for (int i = 0; i < 120; ++i) { g.step(up, 0); p.step(); }
    const glm::quat want = glm::angleAxis(1.0f, glm::vec3(0, 1, 0));
    CHECK(std::abs(glm::dot(want, p.get(box)->curr.rot)) > 0.995f);
}

TEST_CASE("every spawnable shape works in every material and the limit holds") {
    Physics p;
    ground(p);
    for (int i = 0; i < static_cast<int>(spawnCatalogue().size()); ++i)
        for (int m = 0; m < kMaterialCount; ++m) {
            const ObjectId id = spawnAt(p, i, static_cast<MaterialId>(m), 1, {0, 2, 0}, {0, -0.3f, -1}, 0);
            REQUIRE(id != kNoObject);
            CHECK(p.get(id)->mass > 0);
            CHECK(p.get(id)->curr.pos.y > 0);
            p.remove(id);
        }
    for (int i = 0; i < Physics::kMaxSpawned + 50; ++i)
        spawnAt(p, 5, MaterialId::Brick, 1, {static_cast<float>(i % 40), 2, static_cast<float>(i / 40)}, {0, 0, -1}, 0);
    CHECK(p.spawnedCount() == Physics::kMaxSpawned);
}

TEST_CASE("the yard settles, stays standing, and reset restores it exactly") {
    Physics p;
    buildYard(p);
    std::vector<glm::vec3> before;
    for (const Object& o : p.objects()) before.push_back(o.curr.pos);
    p.settle(false);
    for (int i = 0; i < 300; ++i) p.step();
    float worst = 0;
    for (size_t i = 0; i < before.size(); ++i) {
        const Object& o = p.objects()[i];
        const float moved = glm::distance(before[i], o.curr.pos);
        if (moved > 0.2f) MESSAGE(std::string(o.desc.name) << " moved " << moved << " m");
        worst = std::max(worst, moved);
    }
    CHECK(worst < 0.2f);
    CHECK(p.movingCount() == 0);
    for (int i = 0; i < 40; ++i) spawnAt(p, 0, MaterialId::Steel, 1, {-11, 4, 4}, {0, -0.2f, -1}, 0);
    for (int i = 0; i < 120; ++i) p.step();
    buildYard(p);
    REQUIRE(p.objects().size() == before.size());
    for (size_t i = 0; i < before.size(); ++i) CHECK(p.objects()[i].curr.pos == before[i]);
    CHECK(p.spawnedCount() == 0);
}

TEST_CASE("slow motion is only a change of rate: settings apply live") {
    Physics p;
    ground(p);
    const ObjectId id = drop(p, MaterialId::Wood, {0, 5, 0});
    PhysicsSettings s;
    s.gravity = 1.62f;
    p.apply(s);
    for (int i = 0; i < 60; ++i) p.step();
    CHECK(5 - p.get(id)->curr.pos.y == doctest::Approx(0.81f).epsilon(0.03));
}
