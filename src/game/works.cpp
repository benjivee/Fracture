// The works north and south of the industrial district: five big halls and two chimneys, each of them made of parts like any other building.
#include "game/city_buildings.h"
#include "game/district.h"
#include "game/kit.h"
#include "game/shapes.h"

namespace fr {
namespace {
using M = MaterialId;
constexpr float kTurned = 3.1415927f;
float f(int i) { return static_cast<float>(i); }

// A tall chimney of concrete rings, narrower at the top and with red bands.
void buildStack(Destruction& d, const char* name, glm::vec3 at, float height, float wide) {
    d.site(name, at);
    Kit k{d, at};
    k.ground({wide + 1.6f, 1.0f, wide + 1.6f});
    const int rings = static_cast<int>(height / 2.4f);
    const float h = height / f(rings);
    auto half = [&](int i) { return wide * 0.5f * (1 - 0.36f * f(i) / f(rings)); };
    for (int i = 0; i < rings; ++i) k.drum("Chimney ring", {0, 0.15f + h * f(i), 0}, half(i), half(i + 1), h, M::Concrete, i > rings - 9 && (rings - i) % 2 ? glm::vec3(0.62f, 0.10f, 0.05f) : glm::vec3(0.60f, 0.59f, 0.56f), 0.35f);
}
}

void District::works() {
    Destruction& d = destruction_;
    // North of the wall their gates look at the district, in the south too.
    float top = buildShape(d, ShapeSpec{.name = "Rolling mill", .plan = gridShape(8, 4, {5.4f, 5.2f}), .levels = 2, .level = 5.2f, .skin = Skin::Banded, .paint = {0.42f, 0.47f, 0.50f}, .frame = {0.16f, 0.18f, 0.20f}, .yaw = kTurned}, {-20, 0, -58});
    { Kit k{d, {-20, 0, -58}}; addRoof(k, Roof::Saw, {0, top, 0}, 43.0f, 20.6f, 2.6f, {0.30f, 0.34f, 0.36f}, true, 6); }
    buildShape(d, ShapeSpec{.name = "Machine works", .plan = gridShape(5, 4, {5.8f, 5.0f}, [](int i, int j) { return i > 1 || j < 2; }), .levels = 4, .level = 4.4f, .skin = Skin::Stone, .paint = {0.46f, 0.26f, 0.19f}, .frame = {0.14f, 0.13f, 0.12f}, .yaw = kTurned,
                            .there = [](int c, int l) { return l < 3 || c < 9; }, .lift = 2}, {32, 0, -64});
    buildShape(d, ShapeSpec{.name = "Assembly hall", .plan = stadiumShape(5, 5.2f, 8.4f, 4), .levels = 2, .level = 5.0f, .skin = Skin::Glass, .paint = {0.22f, 0.36f, 0.40f}, .frame = {0.12f, 0.14f, 0.16f}, .yaw = kTurned, .lift = 1, .heavy = 1.2f}, {72, 0, -60});
    buildShape(d, ShapeSpec{.name = "Cable works", .plan = waveShape(8, 5.4f, 6.0f, 0.6f), .levels = 2, .level = 5.6f, .skin = Skin::Banded, .paint = {0.50f, 0.42f, 0.30f}, .frame = {0.20f, 0.17f, 0.13f}, .top = Top::Slope, .lift = 3, .heavy = 1.6f}, {-12, 0, 101});
    top = buildShape(d, ShapeSpec{.name = "Boiler works", .plan = arcShape(7, 2, 5.6f, 7.0f, 0.7f), .levels = 3, .level = 4.8f, .skin = Skin::Stone, .paint = {0.34f, 0.40f, 0.42f}, .frame = {0.50f, 0.28f, 0.05f}, .there = [](int c, int l) { return l < 2 || c >= 4; }, .lift = 6}, {54, 0, 106});
    buildStack(d, "Tall chimney", {8, 0, -62}, 46, 4.2f);
    buildStack(d, "Second chimney", {16, 0, -60}, 38, 3.6f);
}
} // namespace fr
