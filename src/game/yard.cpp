#include "game/yard.h"
#include "game/kit.h"
#include "tools/spawner.h"

namespace fr {
namespace {
struct Builder {
    Physics& p;
    Destruction* breaks = nullptr;

    ObjectId fixed(glm::vec3 at, glm::vec3 size, MaterialId m, int surface = -1, glm::vec3 tint = glm::vec3(1),
                   glm::quat rot = {1, 0, 0, 0}) {
        ObjectDesc d;
        d.name = "Structure";
        d.size = size;
        d.mat = m;
        d.surface = surface;
        d.tint = tint;
        d.dynamic = false;
        d.at = {at, rot};
        if (!breaks || at.y < 0) return p.add(d);            // the ground
        d.dynamic = true;
        if (m == MaterialId::Steel) d.fill = size.x * size.z > 60 ? 0.04f : size.x * size.y * size.z > 5 ? 0.06f : 0.3f;
        Kit k{*breaks, {0, 0, 0}};
        return at.y - size.y * 0.5f < 0.12f || rot.w < 0.999f ? k.root(d) : k.add(d);
    }
    void site(const char* name, glm::vec3 at) { if (breaks) breaks->site(name, at, true); }
    ObjectId prop(int item, MaterialId m, glm::vec3 at, float yaw = 0, float scale = 1, glm::vec3 tint = glm::vec3(-1)) {
        ObjectDesc d = describe(item, m, scale);
        if (tint.x >= 0) d.tint = tint;
        d.at = {at, glm::angleAxis(yaw, glm::vec3(0, 1, 0))};
        return p.add(d);
    }
};
enum Item { Block, Crate, Beam, Plank, Slab, Brick, Column, Barrel, Ball, Rock };
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt);
constexpr int kPainted = static_cast<int>(Surface::PaintedMetal), kHazard = static_cast<int>(Surface::Hazard);
constexpr int kSmooth = static_cast<int>(Surface::PaintedSmooth);
} // namespace

YardInfo buildYard(Physics& p, Destruction* d) {
    const bool inDistrict = d != nullptr;
    p.clear();
    Builder b{p, d};
    YardInfo info;
    using M = MaterialId;

    // Ground: compacted dirt with an asphalt pad in the middle.
    if (inDistrict) b.fixed({6, -0.55f, 17}, {180, 1, 206}, M::Stone, static_cast<int>(Surface::Wild), glm::vec3(0));       // from the dry hills to the coast, and up to where the city begins
    else b.fixed({0, -0.55f, 0}, {400, 1, 400}, M::Stone, kDirt);
    if (!inDistrict) b.fixed({0, -0.50f, 0}, {52, 1, 44}, M::Concrete, kAsphalt);

    // Perimeter walls with pillars.
    for (float side : {-1.0f, 1.0f}) {
        for (int i = 0; i < 13; ++i) {
            const float t = (static_cast<float>(i) - 6.0f) * 4.0f;
            if (i % 5 == 0) b.site("Yard wall", {t, 0, side * 24.0f});
            const bool gate = inDistrict && side > 0 && (i == 9 || i == 10);
            if (!gate) b.fixed({t, 1.4f, side * 24.0f}, {3.92f, 2.8f, 0.22f}, M::Concrete);
            if (!gate || i == 10) b.fixed({t + 2.0f, 1.5f, side * 24.0f}, {0.36f, 3.0f, 0.40f}, M::Concrete, -1, glm::vec3(0.82f));
        }
        for (int i = 0; i < 11; ++i) {
            const float t = (static_cast<float>(i) - 5.0f) * 4.0f;
            if (i % 4 == 0) b.site("Yard wall", {side * 28.0f, 0, t});
            const bool gate = inDistrict && side > 0 && (i == 5 || i == 6);
            if (!gate) b.fixed({side * 28.0f, 1.4f, t}, {0.22f, 2.8f, 3.92f}, M::Concrete);
            if (!gate || i == 6) b.fixed({side * 28.0f, 1.5f, t + 2.0f}, {0.40f, 3.0f, 0.36f}, M::Concrete, -1, glm::vec3(0.82f));
        }
    }

    // Loading dock: raised slab, ramp, stairs and a steel canopy.
    b.site("Loading dock", {-15, 0, -14});
    b.fixed({-15, 0.6f, -14}, {14, 1.2f, 10}, M::Concrete);
    b.fixed({-15, 1.08f, -8.96f}, {14, 0.24f, 0.10f}, M::Steel, kHazard);
    b.fixed({-5.05f, 0.33f, -14}, {6.2f, 0.25f, 4}, M::Concrete, -1, glm::vec3(0.9f),
            glm::angleAxis(-std::atan2(1.2f, 6.0f), glm::vec3(0, 0, 1)));
    for (int i = 0; i < 6; ++i) {
        const float h = 0.2f * static_cast<float>(i + 1) - 0.2f + 0.2f;
        b.fixed({-18, h * 0.5f, -7.2f - 0.3f * static_cast<float>(i)}, {3, h, 0.32f}, M::Concrete, -1, glm::vec3(0.88f));
    }
    for (float x : {-21.0f, -15.0f, -9.0f})
        for (float z : {-18.0f, -10.0f}) b.fixed({x, 3.0f, z}, {0.24f, 3.6f, 0.24f}, M::Steel, kSmooth, {0.75f, 0.2f, 0.08f});
    for (float z : {-18.0f, -14.0f, -10.0f}) b.fixed({-15, 4.9f, z}, {13.4f, 0.26f, 0.18f}, M::Steel, kSmooth, {0.75f, 0.2f, 0.08f});
    b.fixed({-15, 5.1f, -14}, {14, 0.12f, 9.6f}, M::Steel, kPainted, {0.55f, 0.58f, 0.60f});

    // Shipping containers.
    b.site("Containers", {18, 0, -14});
    b.fixed({18, 1.3f, -16}, {12.2f, 2.6f, 2.44f}, M::Steel, kPainted, {0.10f, 0.28f, 0.45f});
    b.fixed({19, 1.3f, -12.5f}, {12.2f, 2.6f, 2.44f}, M::Steel, kPainted, {0.62f, 0.18f, 0.08f});
    b.fixed({17.6f, 3.9f, -15.2f}, {12.2f, 2.6f, 2.44f}, M::Steel, kPainted, {0.72f, 0.50f, 0.10f},
            glm::angleAxis(0.05f, glm::vec3(0, 1, 0)));

    // Material samples: one block and one ball of each material on plinths.
    b.site("Samples", {0, 0, -4});
    for (int i = 0; i < kMaterialCount; ++i) {
        const float x = -8.75f + 2.5f * static_cast<float>(i);
        const M m = static_cast<M>(i);
        b.fixed({x, 0.35f, -4}, {1.5f, 0.7f, 1.0f}, M::Concrete, -1, glm::vec3(0.72f));
        b.prop(Block, m, {x - 0.32f, 1.01f, -4}, 0.25f, 1.0f);
        b.prop(Ball, m, {x + 0.40f, 0.96f, -4}, 0, 1.0f);
    }

    // A pyramid of wooden crates.
    for (int row = 0; row < 5; ++row)
        for (int i = 0; i < 5 - row; ++i)
            b.prop(Crate, M::Wood, {10.0f + 0.86f * (static_cast<float>(i) - static_cast<float>(4 - row) * 0.5f),
                                    0.41f + 0.805f * static_cast<float>(row), 3.0f}, 0.0f);

    // A dry-stacked brick wall, no mortar. Bricks lie across the wall, so it is 22 cm thick.
    for (int row = 0; row < 14; ++row)
        for (int i = 0; i < 18; ++i)
            b.prop(Brick, M::Brick, {-12.0f + 0.1125f * (static_cast<float>(i) + (row % 2 ? 0.3f : 0.0f)),
                                     0.0355f + 0.0702f * static_cast<float>(row), 3.0f}, 1.5707963f);

    // Drums, beams, planks and rocks.
    const glm::vec3 paints[4] = {{0.10f, 0.30f, 0.60f}, {0.70f, 0.14f, 0.06f}, {0.75f, 0.55f, 0.08f}, {0.12f, 0.36f, 0.20f}};
    for (int i = 0; i < 7; ++i) {
        ObjectDesc d = describe(Barrel, M::Steel, 1);
        d.surface = kSmooth;
        d.tint = paints[i % 4];
        d.at.pos = {-20.0f + 0.7f * static_cast<float>(i % 4) + (i > 3 ? 0.35f : 0.0f), i > 3 ? 1.37f : 0.46f, 6.0f};
        p.add(d);
    }
    for (int i = 0; i < 4; ++i) b.prop(Beam, M::Steel, {16.0f + 0.3f * static_cast<float>(i), 0.11f, 7}, 0.02f * static_cast<float>(i));
    for (int i = 0; i < 6; ++i) b.prop(Plank, M::Wood, {-4.5f + 0.02f * static_cast<float>(i), 0.03f + 0.052f * static_cast<float>(i), 5.5f}, 1.2f);
    b.prop(Rock, M::Stone, {20, 0.44f, 0}, 0.4f, 1.6f);
    b.prop(Rock, M::Stone, {21.8f, 0.35f, 1.4f}, 1.9f, 1.0f);
    b.prop(Rock, M::Stone, {19.0f, 0.3f, 2.0f}, 2.6f, 0.7f);

    // Gantry with a hanging steel ball, about 800 kg.
    b.site("Gantry", {4, 0, 13.5f});
    for (float x : {1.0f, 7.0f}) b.fixed({x, 2.9f, 13.5f}, {0.3f, 5.8f, 0.3f}, M::Steel, kSmooth, {0.75f, 0.52f, 0.06f});
    info.beam = b.fixed({4, 5.95f, 13.5f}, {6.9f, 0.34f, 0.34f}, M::Steel, kSmooth, {0.75f, 0.52f, 0.06f});
    ObjectDesc ball;
    ball.name = "Wrecking ball";
    ball.shape = ShapeKind::Sphere;
    ball.size = glm::vec3(0.58f);
    ball.mat = M::Steel;
    ball.tint = glm::vec3(0.35f);
    ball.at.pos = {4, 1.3f, 13.5f};
    info.ball = p.add(ball);
    p.tie(info.ball, {4, 5.78f, 13.5f}, 5.78f - 1.59f);

    // Everything starts at rest and wakes when touched.
    p.settle();
    p.system().OptimizeBroadPhase();
    return info;
}
} // namespace fr
