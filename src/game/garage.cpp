#include "game/garage.h"
#include "game/kit.h"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace fr {
namespace {
using M = MaterialId;
using Piece = VehicleModel::Piece;
const glm::vec3 kPaint(-1), kDark(0.05f, 0.055f, 0.06f), kGlass(0.05f, 0.07f, 0.09f), kLamp(0.90f, 0.88f, 0.80f), kRear(0.60f, 0.03f, 0.02f), kBare(0.42f, 0.43f, 0.44f);
constexpr Grip kWelded{60, 200, 40, 30, 60000};

std::vector<VehicleModel::Wheel> axles(std::initializer_list<float> xs, float z, float radius, float wide, float steersFrom) {
    std::vector<VehicleModel::Wheel> w;
    for (float x : xs) for (float side : {-1.0f, 1.0f}) w.push_back({{x, radius, side * z}, radius, wide, x > steersFrom});
    return w;
}

std::vector<VehicleModel> makeModels() {
    std::vector<VehicleModel> m;
    m.push_back({"Racer", "Fast and light", {
        {"Racer", {0, 0.42f, 0}, {4.1f, 0.26f, 1.44f}, M::Steel, kDark, 0.07f, true},
        {"Racer body", {0, 0.71f, 0}, {4.4f, 0.32f, 1.86f}, M::Steel, kPaint, 0.015f},
        {"Racer windows", {-0.30f, 1.04f, 0}, {1.8f, 0.34f, 1.42f}, M::Glass, kGlass, 0.05f},
        {"Racer roof", {-0.35f, 1.24f, 0}, {1.4f, 0.06f, 1.38f}, M::Steel, kPaint, 0.10f},
        {"Racer stripe", {1.45f, 0.875f, 0}, {1.4f, 0.01f, 0.40f}, M::Plastic, {0.90f, 0.88f, 0.84f}},
        {"Racer strut", {-1.95f, 0.98f, -0.6f}, {0.10f, 0.22f, 0.05f}, M::Steel, kDark, 0.5f},
        {"Racer strut", {-1.95f, 0.98f, 0.6f}, {0.10f, 0.22f, 0.05f}, M::Steel, kDark, 0.5f},
        {"Racer wing", {-1.98f, 1.115f, 0}, {0.36f, 0.05f, 1.80f}, M::Plastic, kPaint},
        {"Racer light", {2.215f, 0.74f, 0}, {0.03f, 0.09f, 1.6f}, M::Plastic, kLamp},
        {"Racer light", {-2.215f, 0.74f, 0}, {0.03f, 0.09f, 1.6f}, M::Plastic, kRear}},
        axles({1.38f, -1.38f}, 0.84f, 0.34f, 0.24f, 0), {0.62f, 0.05f, 0.02f}, 34, 12, 1.7f, 300e3f, 25, {2.2f, 0.75f, 0}, {0.92f, 0.45f}, {0.75f, 1.15f, 0}, 6.2f, 1.9f});
    m.push_back({"Car", "An ordinary car", {
        {"Car", {0, 0.51f, 0}, {3.9f, 0.32f, 1.40f}, M::Steel, kDark, 0.045f, true},
        {"Car body", {0, 0.86f, 0}, {4.3f, 0.38f, 1.80f}, M::Steel, kPaint, 0.015f},
        {"Car windows", {-0.25f, 1.27f, 0}, {2.3f, 0.44f, 1.56f}, M::Glass, kGlass, 0.05f},
        {"Car roof", {-0.25f, 1.53f, 0}, {2.1f, 0.08f, 1.52f}, M::Steel, kPaint, 0.10f},
        {"Car light", {2.17f, 0.90f, 0}, {0.04f, 0.13f, 1.6f}, M::Plastic, kLamp},
        {"Car light", {-2.17f, 0.90f, 0}, {0.04f, 0.13f, 1.6f}, M::Plastic, kRear}},
        axles({-1.32f, 1.32f}, 0.81f, 0.33f, 0.22f, 0), {0.04f, 0.20f, 0.42f}, 25, 8, 1.3f, 300e3f, 20, {2.15f, 0.95f, 0}, {0.90f, 0.60f}, {1.05f, 1.35f, 0}, 6.4f, 2.1f});
    m.push_back({"Ram truck", "Nine tonnes behind a steel plate", {
        {"Truck", {0, 0.85f, 0}, {6.6f, 0.40f, 1.50f}, M::Steel, kDark, 0.11f, true},
        {"Ram plate", {3.39f, 1.10f, 0}, {0.18f, 1.60f, 2.70f}, M::Steel, {0.70f, 0.45f, 0.03f}, 0.30f, true},
        {"Hood", {2.50f, 1.45f, 0}, {1.58f, 0.80f, 2.00f}, M::Steel, kPaint, 0.03f},
        {"Cab", {0.96f, 1.85f, 0}, {1.48f, 1.60f, 2.30f}, M::Steel, kPaint, 0.025f},
        {"Windscreen", {1.72f, 2.25f, 0}, {0.04f, 0.66f, 2.00f}, M::Glass, kGlass, 0.5f},
        {"Side window", {1.00f, 2.25f, -1.17f}, {1.00f, 0.60f, 0.04f}, M::Glass, kGlass, 0.5f},
        {"Side window", {1.00f, 2.25f, 1.17f}, {1.00f, 0.60f, 0.04f}, M::Glass, kGlass, 0.5f},
        {"Truck bed", {-1.52f, 1.13f, 0}, {3.44f, 0.16f, 2.40f}, M::Steel, kBare, 0.12f},
        {"Side board", {-1.52f, 1.61f, -1.15f}, {3.44f, 0.80f, 0.10f}, M::Wood, {0.75f, 0.62f, 0.45f}},
        {"Side board", {-1.52f, 1.61f, 1.15f}, {3.44f, 0.80f, 0.10f}, M::Wood, {0.75f, 0.62f, 0.45f}},
        {"Tail board", {-3.19f, 1.61f, 0}, {0.10f, 0.80f, 2.20f}, M::Wood, {0.75f, 0.62f, 0.45f}},
        {"Ballast", {-1.70f, 1.46f, 0}, {1.40f, 0.50f, 1.60f}, M::Concrete, glm::vec3(1), 0.7f}},
        axles({2.15f, -1.25f, -2.45f}, 0.93f, 0.50f, 0.34f, 1), {0.10f, 0.22f, 0.13f}, 21, 7, 1.2f, 2.5e6f, 60, {3.48f, 1.50f, 0}, {1.35f, 1.20f}, {1.80f, 2.35f, 0}, 9.5f, 3.4f});
    m.push_back({"Bulldozer", "Slow. Pushes walls over, and turns on the spot", {
        {"Bulldozer", {-0.2f, 0.95f, 0}, {3.6f, 0.90f, 1.30f}, M::Steel, kDark, 0.28f, true},
        {"Blade arm", {1.90f, 0.80f, -0.5f}, {0.60f, 0.25f, 0.20f}, M::Steel, kPaint, 0.5f, true},
        {"Blade arm", {1.90f, 0.80f, 0.5f}, {0.60f, 0.25f, 0.20f}, M::Steel, kPaint, 0.5f, true},
        {"Blade", {2.29f, 0.90f, 0}, {0.18f, 1.40f, 3.10f}, M::Steel, kBare, 0.35f, true},
        {"Track guard", {-0.2f, 1.13f, -0.95f}, {3.9f, 0.08f, 0.60f}, M::Steel, kPaint, 0.4f},
        {"Track guard", {-0.2f, 1.13f, 0.95f}, {3.9f, 0.08f, 0.60f}, M::Steel, kPaint, 0.4f},
        {"Engine", {0.65f, 1.75f, 0}, {1.90f, 0.70f, 1.16f}, M::Steel, kPaint, 0.12f},
        {"Cab", {-1.0f, 2.15f, 0}, {1.40f, 1.50f, 1.50f}, M::Steel, kPaint, 0.03f},
        {"Windscreen", {-0.28f, 2.47f, 0}, {0.04f, 0.66f, 1.30f}, M::Glass, kGlass, 0.5f},
        {"Side window", {-1.0f, 2.45f, -0.77f}, {1.10f, 0.70f, 0.04f}, M::Glass, kGlass, 0.5f},
        {"Side window", {-1.0f, 2.45f, 0.77f}, {1.10f, 0.70f, 0.04f}, M::Glass, kGlass, 0.5f},
        {"Counterweight", {-2.25f, 1.05f, 0}, {0.50f, 0.90f, 1.60f}, M::Steel, kDark, 0.5f, true},
        {"Exhaust", {1.10f, 2.45f, 0.35f}, {0.12f, 0.70f, 0.12f}, M::Steel, kDark, 0.4f}},
        axles({1.35f, 0.3f, -0.7f, -1.75f}, 0.95f, 0.42f, 0.44f, 99), {0.80f, 0.50f, 0.03f}, 8, 5, 1.3f, 6e6f, 100, {2.40f, 1.58f, 0}, {1.55f, 1.35f}, {-0.2f, 2.55f, 0}, 8.5f, 3.6f, true});
    m.push_back({"Rocket truck", "Click fires rockets where you look", {
        {"Rocket truck", {0, 0.85f, 0}, {6.0f, 0.40f, 1.40f}, M::Steel, kDark, 0.12f, true},
        {"Hull", {-0.1f, 1.45f, 0}, {5.8f, 0.80f, 2.30f}, M::Steel, kPaint, 0.05f},
        {"Cab", {1.70f, 2.15f, 0}, {1.60f, 0.60f, 2.00f}, M::Steel, kPaint, 0.05f},
        {"Windscreen", {2.52f, 2.18f, 0}, {0.04f, 0.36f, 1.80f}, M::Glass, kGlass, 0.5f},
        {"Turret", {-1.0f, 2.10f, 0}, {1.40f, 0.50f, 1.50f}, M::Steel, kPaint, 0.12f},
        {"Truck light", {2.815f, 1.50f, -0.8f}, {0.03f, 0.16f, 0.30f}, M::Plastic, kLamp},
        {"Truck light", {2.815f, 1.50f, 0.8f}, {0.03f, 0.16f, 0.30f}, M::Plastic, kLamp}},
        axles({2.10f, 0.85f, -0.95f, -2.20f}, 0.88f, 0.48f, 0.34f, 0.5f), {0.20f, 0.21f, 0.13f}, 19, 7, 1.2f, 2.5e6f, 60, {3.0f, 1.45f, 0}, {1.15f, 1.10f}, {2.60f, 2.55f, 0}, 9.0f, 3.6f, false, true});
    // These stand in front of the buildings they belong to.
    const glm::vec3 white(0.84f, 0.84f, 0.82f), red(0.62f, 0.04f, 0.03f), blue(0.05f, 0.14f, 0.40f), yellow(0.80f, 0.50f, 0.04f), flash(0.08f, 0.25f, 0.95f);
    m.push_back({"Police car", "Faster than the other cars", {
        {"Police car", {0, 0.51f, 0}, {4.1f, 0.32f, 1.44f}, M::Steel, kDark, 0.05f, true},
        {"Car body", {0, 0.86f, 0}, {4.5f, 0.38f, 1.84f}, M::Steel, kPaint, 0.015f},
        {"Car windows", {-0.25f, 1.26f, 0}, {2.3f, 0.42f, 1.58f}, M::Glass, kGlass, 0.05f},
        {"Car roof", {-0.25f, 1.51f, 0}, {2.1f, 0.08f, 1.54f}, M::Steel, kPaint, 0.10f},
        {"Car door", {-0.25f, 0.86f, -0.935f}, {2.2f, 0.34f, 0.03f}, M::Plastic, blue},
        {"Car door", {-0.25f, 0.86f, 0.935f}, {2.2f, 0.34f, 0.03f}, M::Plastic, blue},
        {"Blue light", {-0.25f, 1.63f, -0.35f}, {0.30f, 0.16f, 0.62f}, M::Plastic, flash},
        {"Red light", {-0.25f, 1.63f, 0.35f}, {0.30f, 0.16f, 0.62f}, M::Plastic, kRear},
        {"Car light", {2.265f, 0.90f, 0}, {0.03f, 0.13f, 1.6f}, M::Plastic, kLamp},
        {"Car light", {-2.265f, 0.90f, 0}, {0.03f, 0.13f, 1.6f}, M::Plastic, kRear}},
        axles({-1.38f, 1.38f}, 0.83f, 0.34f, 0.24f, 0), white, 31, 11, 1.6f, 350e3f, 25, {2.25f, 0.95f, 0}, {0.92f, 0.60f}, {1.05f, 1.34f, 0}, 6.4f, 2.1f});
    m.push_back({"Ambulance", "In a hurry", {
        {"Ambulance", {0, 0.62f, 0}, {5.2f, 0.34f, 1.40f}, M::Steel, kDark, 0.08f, true},
        {"Hood", {2.20f, 1.12f, 0}, {1.00f, 0.66f, 1.96f}, M::Steel, kPaint, 0.03f},
        {"Cab", {1.15f, 1.54f, 0}, {1.10f, 1.50f, 2.00f}, M::Steel, kPaint, 0.02f},
        {"Windscreen", {1.72f, 1.84f, 0}, {0.04f, 0.70f, 1.80f}, M::Glass, kGlass, 0.5f},
        {"Ambulance body", {-1.05f, 1.79f, 0}, {3.30f, 2.00f, 2.10f}, M::Steel, kPaint, 0.012f},
        {"Red stripe", {-1.05f, 1.45f, -1.065f}, {3.2f, 0.28f, 0.03f}, M::Plastic, kRear},
        {"Red stripe", {-1.05f, 1.45f, 1.065f}, {3.2f, 0.28f, 0.03f}, M::Plastic, kRear},
        {"Blue light", {1.15f, 2.37f, -0.6f}, {0.30f, 0.16f, 0.50f}, M::Plastic, flash},
        {"Blue light", {1.15f, 2.37f, 0.6f}, {0.30f, 0.16f, 0.50f}, M::Plastic, flash},
        {"Car light", {2.715f, 1.05f, 0}, {0.03f, 0.18f, 1.7f}, M::Plastic, kLamp}},
        axles({-1.65f, 1.80f}, 0.90f, 0.42f, 0.28f, 0), white, 27, 9, 1.3f, 600e3f, 30, {2.70f, 1.10f, 0}, {0.98f, 0.75f}, {1.50f, 2.00f, 0}, 8.0f, 2.9f});
    m.push_back({"Fire truck", "Twelve tonnes with a ladder on top", {
        {"Fire truck", {0, 0.85f, 0}, {7.4f, 0.40f, 1.50f}, M::Steel, kDark, 0.16f, true},
        {"Bumper", {3.80f, 0.85f, 0}, {0.20f, 0.50f, 2.40f}, M::Steel, white, 0.4f, true},
        {"Cab", {2.80f, 1.90f, 0}, {1.80f, 1.70f, 2.40f}, M::Steel, kPaint, 0.03f},
        {"Windscreen", {3.72f, 2.20f, 0}, {0.04f, 0.80f, 2.20f}, M::Glass, kGlass, 0.5f},
        {"Fire truck body", {-0.95f, 1.95f, 0}, {5.70f, 1.80f, 2.40f}, M::Steel, kPaint, 0.03f},
        {"White stripe", {-0.95f, 1.55f, -1.215f}, {5.6f, 0.22f, 0.03f}, M::Plastic, white},
        {"White stripe", {-0.95f, 1.55f, 1.215f}, {5.6f, 0.22f, 0.03f}, M::Plastic, white},
        {"Ladder", {-0.4f, 3.00f, -0.4f}, {6.6f, 0.22f, 0.12f}, M::Steel, kBare, 0.3f},
        {"Ladder", {-0.4f, 3.00f, 0.4f}, {6.6f, 0.22f, 0.12f}, M::Steel, kBare, 0.3f},
        {"Blue light", {2.8f, 2.84f, -0.8f}, {0.30f, 0.18f, 0.60f}, M::Plastic, flash},
        {"Blue light", {2.8f, 2.84f, 0.8f}, {0.30f, 0.18f, 0.60f}, M::Plastic, flash}},
        axles({2.60f, -1.40f, -2.60f}, 0.95f, 0.50f, 0.34f, 1), red, 21, 7, 1.2f, 1.8e6f, 60, {3.90f, 1.40f, 0}, {1.20f, 1.10f}, {3.10f, 2.40f, 0}, 10.5f, 3.8f});
    m.push_back({"Bus", "Long, heavy and full of glass", {
        {"Bus", {0, 0.72f, 0}, {9.6f, 0.36f, 1.50f}, M::Steel, kDark, 0.10f, true},
        {"Bus side", {0, 1.35f, 0}, {10.0f, 0.90f, 2.40f}, M::Steel, kPaint, 0.012f},
        {"Bus windows", {-1.6f, 2.20f, 0}, {6.4f, 0.80f, 2.30f}, M::Glass, kGlass, 0.03f},
        {"Bus windows", {3.25f, 2.20f, 0}, {3.3f, 0.80f, 2.30f}, M::Glass, kGlass, 0.03f},
        {"Bus roof", {0, 2.68f, 0}, {10.0f, 0.16f, 2.40f}, M::Steel, kPaint, 0.05f},
        {"Black stripe", {0, 1.42f, -1.215f}, {9.6f, 0.12f, 0.03f}, M::Plastic, kDark},
        {"Black stripe", {0, 1.42f, 1.215f}, {9.6f, 0.12f, 0.03f}, M::Plastic, kDark},
        {"Car light", {5.015f, 1.15f, 0}, {0.03f, 0.20f, 2.0f}, M::Plastic, kLamp},
        {"Car light", {-5.015f, 1.15f, 0}, {0.03f, 0.20f, 2.0f}, M::Plastic, kRear}},
        axles({3.20f, -3.00f}, 0.95f, 0.48f, 0.32f, 0), yellow, 22, 6, 1.2f, 1.2e6f, 50, {5.02f, 1.35f, 0}, {1.18f, 0.95f}, {4.20f, 2.30f, 0}, 12.5f, 4.2f});
    m.push_back({"Boat", "Needs water", {
        {"Boat", {-0.3f, 0.40f, 0}, {5.0f, 0.80f, 2.30f}, M::Steel, kPaint, 0.030f, true, 0.85f},
        {"Boat bow", {2.65f, 0.50f, 0}, {0.90f, 0.60f, 1.60f}, M::Steel, kPaint, 0.030f, true, 0.85f},
        {"Boat bow", {3.35f, 0.58f, 0}, {0.50f, 0.44f, 0.80f}, M::Steel, kPaint, 0.030f, false, 0.85f},
        {"Boat side", {-0.3f, 0.95f, -1.10f}, {5.0f, 0.30f, 0.10f}, M::Wood, {0.80f, 0.60f, 0.40f}},
        {"Boat side", {-0.3f, 0.95f, 1.10f}, {5.0f, 0.30f, 0.10f}, M::Wood, {0.80f, 0.60f, 0.40f}},
        {"Boat side", {2.15f, 0.95f, 0}, {0.10f, 0.30f, 2.10f}, M::Wood, {0.80f, 0.60f, 0.40f}},
        {"Boat cabin", {0.5f, 1.20f, 0}, {1.50f, 0.80f, 1.50f}, M::Wood, {0.95f, 0.92f, 0.85f}, 0.15f},
        {"Boat window", {0.5f, 1.90f, 0}, {1.40f, 0.60f, 1.40f}, M::Glass, kGlass, 0.05f},
        {"Boat roof", {0.4f, 2.24f, 0}, {1.90f, 0.08f, 1.70f}, M::Wood, {0.95f, 0.92f, 0.85f}},
        {"Boat engine", {-2.55f, 1.05f, 0}, {0.45f, 0.50f, 0.50f}, M::Steel, kDark, 0.25f}},
        {}, {0.10f, 0.32f, 0.50f}, 17, 5, 1.0f, 500e3f, 30, {3.60f, 0.70f, 0}, {1.10f, 0.50f}, {0.4f, 2.0f, 0}, 9.0f, 3.2f, false, false, true});
    return m;
}
const std::vector<VehicleModel>& models() { static const auto m = makeModels(); return m; }

const VehicleModel* modelOf(const Object& o) {
    if (o.desc.mat != M::Steel || o.debris) return nullptr;
    for (const VehicleModel& m : models()) if (std::string_view(o.desc.name) == m.pieces[0].name) return &m;
    return nullptr;
}
ObjectDesc describe(const Piece& p, glm::vec3 paint) {
    ObjectDesc o = Kit::desc(p.name, p.at, p.size, p.mat);
    if (p.mat != M::Wood && p.mat != M::Concrete) o.surface = static_cast<int>(Surface::PaintedSmooth);
    o.tint = p.tint.x < 0 ? paint : p.tint;
    o.fill = p.fill;
    o.buoy = p.buoy;
    return o;
}
glm::quat yawed(float a) { return glm::angleAxis(a, glm::vec3(0, 1, 0)); }
} // namespace

const VehicleModel& vehicleModel(VehicleKind k) { return models()[static_cast<size_t>(k)]; }

void addCar(Destruction& d, glm::vec3 at, bool alongX, glm::vec3 paint, VehicleKind kind) {
    Kit k{d, at};
    const VehicleModel& m = vehicleModel(kind);
    if (kind != VehicleKind::Car && kind != VehicleKind::Boat) paint = m.paint;
    auto turn = [&](glm::vec3 v) { return alongX ? v : glm::vec3(v.z, v.y, v.x); };
    for (const Piece& p : m.pieces) {
        ObjectDesc o = describe(p, paint);
        o.at.pos = at + turn(p.at);
        o.size = turn(p.size);
        if (p.tough) o.blast = 0.7f;                         // the tank
        k.add(o);
    }
    for (const auto& w : m.wheels) {
        ObjectDesc o = Kit::desc("Wheel", at + turn(w.at + glm::vec3(0, 0.002f, 0)), {w.radius * 2, w.wide, w.radius * 2}, M::Rubber);
        o.shape = ShapeKind::Cylinder;
        o.fill = 0.35f;
        o.at.rot = glm::angleAxis(1.5707963f, alongX ? glm::vec3(1, 0, 0) : glm::vec3(0, 0, 1));
        k.add(o);
    }
}

bool Garage::spawn(VehicleKind kind, glm::vec3 at, float yaw) {
    const VehicleModel& m = vehicleModel(kind);
    const glm::quat q = yawed(yaw);
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const Piece& p : m.pieces) { lo = glm::min(lo, p.at - p.size * 0.5f); hi = glm::max(hi, p.at + p.size * 0.5f); }
    for (const auto& [id, spot] : physics_.inside(at + q * ((lo + hi) * 0.5f), (hi - lo) * 0.5f, q, kNoObject))
        if (const Object& o = physics_.objects()[id]; !o.desc.dynamic || o.mass > 60) return false;   // it can stand on crumbs, not on much else
    if (static_cast<int>(vehicles_.size()) >= kMaxSpawned) {                               // the oldest empty one makes room
        const int old = driving_ == 0 ? 1 : 0;
        for (ObjectId id : physics_.bodyMembers(vehicles_[static_cast<size_t>(old)].frame)) destruction_.remove(id);
        vehicles_.erase(vehicles_.begin() + old);
        if (driving_ > old) --driving_;
    }
    destruction_.site("Vehicle", at, true);
    std::vector<ObjectId> ids;
    for (const Piece& p : m.pieces) {
        ObjectDesc o = describe(p, m.paint);
        o.at = {at + q * p.at, q};
        if (p.tough) o.armour = m.armour;
        const ObjectId id = destruction_.part(o);
        if (id == kNoObject) return false;
        for (ObjectId other : ids) destruction_.join(other, id, p.mat == M::Glass ? grip::Putty : kWelded);
        ids.push_back(id);
    }
    Vehicle v;
    v.model = &m;
    v.frame = ids[0];
    v.wheels.resize(m.wheels.size());
    vehicles_.push_back(v);
    for (ObjectId id : ids) destruction_.adopt(id);          // while they still stand apart
    return true;
}

ObjectId Garage::frameOf(ObjectId part) const {
    for (ObjectId id : physics_.bodyMembers(part)) if (modelOf(physics_.objects()[id])) return id;
    return kNoObject;
}

bool Garage::enter(ObjectId frame) {
    const Object* o = physics_.get(frame);
    const VehicleModel* m = o && o->desc.dynamic ? modelOf(*o) : nullptr;
    if (!m) return false;
    for (size_t i = 0; i < vehicles_.size(); ++i) if (vehicles_[i].frame == frame) { driving_ = static_cast<int>(i); input = {}; return true; }
    // A parked car: its wheels stop being loose parts, and its frame gets tougher than that of an empty one.
    Vehicle v;
    v.model = m;
    v.frame = frame;
    if (o->desc.size.z > o->desc.size.x) v.turn = yawed(-1.5707963f);
    v.wheels.resize(m->wheels.size());
    destruction_.adopt(frame);
    destruction_.brace(frame, m->hold);
    for (ObjectId id : physics_.bodyMembers(frame)) if (std::string_view(physics_.objects()[id].desc.name) == "Wheel") destruction_.remove(id);
    Object* own = physics_.get(frame);
    if (!own) return false;
    own->desc.blast = 0;
    own->desc.armour = m->armour;
    own->damage = 0;
    vehicles_.push_back(v);
    driving_ = static_cast<int>(vehicles_.size()) - 1;
    input = {};
    return true;
}

glm::quat Garage::rotation(const Vehicle& v, float alpha) const {
    const Object& o = physics_.objects()[v.frame];
    return glm::slerp(o.prev.rot, o.curr.rot, alpha) * v.turn;
}
glm::vec3 Garage::place(const Vehicle& v, glm::vec3 at, float alpha) const {
    const Object& o = physics_.objects()[v.frame];
    return glm::mix(o.prev.pos, o.curr.pos, alpha) + rotation(v, alpha) * (at - v.model->pieces[0].at);
}
float Garage::speed(const Vehicle& v) const {
    const Object* o = physics_.objects()[v.frame].alive ? &physics_.objects()[v.frame] : nullptr;
    if (!o) return 0;
    const JPH::BodyInterface& bi = const_cast<Physics&>(physics_).bodies();
    return glm::dot(toGlm(bi.GetLinearVelocity(o->body)), rotation(v, 1) * glm::vec3(1, 0, 0));
}
float Garage::health(const Vehicle& v) const { return 1 - destruction_.wear(v.frame); }

glm::vec3 Garage::leave() {
    if (driving_ < 0) return {};
    const Vehicle v = vehicles_[static_cast<size_t>(driving_)];
    driving_ = -1;
    input = {};
    const glm::quat q = rotation(v, 1);
    float wide = 0.9f, high = 1.5f;
    for (const Piece& p : v.model->pieces) { wide = std::max(wide, p.at.z + p.size.z * 0.5f); high = std::max(high, p.at.y + p.size.y * 0.5f); }
    const glm::vec3 mid = place(v, {0, 1.1f, 0}, 1);
    for (const glm::vec3 to : {glm::vec3(0, 0, -wide - 0.6f), glm::vec3(0, 0, wide + 0.6f), glm::vec3(-v.model->nose.x - 1.0f, 0, 0), glm::vec3(v.model->nose.x + 1.0f, 0, 0)}) {
        glm::vec3 out = q * to;
        out.y = 0;
        const float far = glm::length(out);
        if (far < 0.5f || physics_.probe(mid, out / far, far + 0.4f, v.frame)) continue;
        if (const auto floor = physics_.probe(mid + out + glm::vec3(0, 0.6f, 0), {0, -1, 0}, 4, v.frame); floor && floor->point.y < place(v, {0, v.model->boat ? 3.0f : 0.5f, 0}, 1).y) return floor->point + glm::vec3(0, 0.05f, 0);
    }
    return place(v, {0, high, 0}, 1) + glm::vec3(0, 0.3f, 0);                              // hemmed in: on the roof
}

void Garage::upright() {
    if (driving_ < 0) return;
    Vehicle& v = vehicles_[static_cast<size_t>(driving_)];
    const Object& o = physics_.objects()[v.frame];
    const glm::vec3 f = rotation(v, 1) * glm::vec3(1, 0, 0);
    const glm::quat turn = yawed(std::atan2(-f.z, f.x)) * glm::inverse(rotation(v, 1));
    JPH::BodyInterface& bi = physics_.bodies();
    JPH::RVec3 p;
    JPH::Quat r;
    bi.GetPositionAndRotation(o.body, p, r);
    const glm::vec3 pivot = o.curr.pos;
    bi.SetPositionAndRotation(o.body, toJolt(pivot + turn * (toGlm(p) - pivot) + glm::vec3(0, 1.0f, 0)), toJolt(glm::normalize(turn * toGlm(r))), JPH::EActivation::Activate);
    bi.SetLinearAndAngularVelocity(o.body, JPH::Vec3::sZero(), JPH::Vec3::sZero());
    v.over = 0;
}

void Garage::step() {
    ++tick_;
    for (size_t i = 0; i < vehicles_.size();) {
        Vehicle& v = vehicles_[i];
        const Object* o = physics_.get(v.frame);
        const bool on = static_cast<int>(i) == driving_, there = o && modelOf(*o) == v.model;
        if (there && o->damage < o->desc.armour) { drive(v, on); ++i; continue; }
        if (there) {                                                                       // beaten up beyond what it can take
            const glm::vec3 at = o->curr.pos;
            destruction_.remove(v.frame);
            destruction_.explode(at, 1.5f, true);
            if (on) wreck_ = at;
        } else if (on) wreck_ = o ? o->curr.pos : physics_.objects()[v.frame].curr.pos;
        vehicles_.erase(vehicles_.begin() + static_cast<long>(i));
        if (on) driving_ = -1;
        else if (driving_ > static_cast<int>(i)) --driving_;
    }
}

void Garage::drive(Vehicle& v, bool on) {
    JPH::BodyInterface& bi = physics_.bodies();
    const VehicleModel& m = *v.model;
    const Object& o = physics_.objects()[v.frame];
    if (!o.desc.dynamic) return;                                                           // put down this very step
    for (auto& w : v.wheels) w.before = w.drop;
    const glm::quat q = rotation(v, 1);
    const glm::vec3 up = q * glm::vec3(0, 1, 0), ahead = q * glm::vec3(1, 0, 0);
    const float deep = water ? water->depth(o.curr.pos) : 0;
    v.flooded = !m.boat && deep > 0.35f;
    DriveInput in = on ? input : DriveInput{0, 0, true, false};
    if (v.flooded || (m.boat && deep < -0.5f)) in.gas = 0;
    if (on && !bi.IsActive(o.body)) bi.ActivateBody(o.body);
    else if (!bi.IsActive(o.body)) {
        if ((tick_ + static_cast<int>(v.frame)) % 30 == 0 && deep <= 0 && !physics_.probe(place(v, m.pieces[0].at, 1), -up, m.pieces[0].at.y + 0.4f, v.frame)) bi.ActivateBody(o.body);   // the floor has gone
        return;
    }
    // The springs push every step, which keeps the engine from ever putting it to sleep. So that is done here.
    v.calm = !on && bi.GetLinearVelocity(o.body).LengthSq() < 4e-3f && bi.GetAngularVelocity(o.body).LengthSq() < 4e-3f ? v.calm + 1 : 0;
    if (v.calm > 40) { v.calm = 0; bi.DeactivateBody(o.body); return; }
    bi.SetUserData(o.body, on ? Physics::kUnstoppable : 0);
    v.over = up.y < 0.35f ? v.over + 1 : 0;
    const float n = std::max(1.0f, static_cast<float>(m.wheels.size())), mass = physics_.bodyMass(v.frame), share = mass / n, dt = Physics::kStep;
    const float g = std::max(1.0f, physics_.settings().gravity);
    const glm::vec3 com = toGlm(bi.GetCenterOfMassPosition(o.body));
    const float fast = glm::dot(toGlm(bi.GetLinearVelocity(o.body)), ahead);
    const float most = m.tracks ? 0 : 0.60f / (1 + fast * fast / 90);
    v.steer += std::clamp(-in.steer * most - v.steer, -3.0f * dt, 3.0f * dt);
    const float spin = m.tracks && !in.brake ? -in.steer * 1.2f * (in.gas < 0 ? -1.0f : 1.0f) : 0;       // radians a second, on the spot
    v.boosting = in.boost && in.gas > 0;
    const float target = in.gas * (in.gas > 0 ? m.topSpeed * (v.boosting ? 1.45f : 1.0f) : m.topSpeed * 0.45f), power = m.pull * (v.boosting ? 2.0f : 1.0f);
    constexpr float kRest = 0.12f, kReach = 0.35f;                                         // how far the springs give under its own weight, and where the rays start
    v.grounded = false;
    if (m.boat && deep > -0.5f && up.y > 0.3f) {                                           // the screw pushes, the keel keeps it from sliding sideways
        v.grounded = true;
        const glm::vec3 fwd = glm::normalize(glm::vec3(ahead.x, 0, ahead.z)), side(-fwd.z, 0, fwd.x), vel = toGlm(bi.GetLinearVelocity(o.body));
        const float push = in.brake ? -fast * 1.5f : in.gas == 0 ? -fast * 0.35f : std::clamp((target - fast) * 1.5f, -power, power);
        bi.AddForce(o.body, toJolt((fwd * push - side * glm::dot(vel, side) * 2.2f) * mass));
        glm::vec3 w = toGlm(bi.GetAngularVelocity(o.body));
        w.y += (-in.steer * 0.95f * std::clamp(fast / 5, -1.0f, 1.0f) - w.y) * 3.0f * dt;
        bi.SetAngularVelocity(o.body, toJolt(glm::vec3(w.x * 0.98f, w.y, w.z * 0.98f)));
    }
    for (size_t i = 0; i < m.wheels.size(); ++i) {
        const VehicleModel::Wheel& w = m.wheels[i];
        Vehicle::Wheel& s = v.wheels[i];
        const glm::vec3 hub = place(v, w.at, 1);
        const auto hit = physics_.probe(hub + up * kReach, -up, kReach + w.radius + kRest, v.frame);
        const float give = hit ? std::min(kReach, kReach + w.radius + kRest - hit->distance) : 0;
        const float closing = (give - (kRest - s.drop)) / dt;
        s.drop = kRest - give;
        s.load = 0;
        const glm::vec3 fwd0 = w.steers ? glm::angleAxis(v.steer, up) * ahead : ahead;
        s.spin = std::fmod(s.spin + (in.brake && on ? 0 : fast) / w.radius * dt, 6.2831853f);
        if (!hit) continue;
        v.grounded = true;
        const float k = share * g / kRest, c = 1.1f * std::sqrt(k * share);
        s.load = std::clamp(k * give + c * std::clamp(closing, -4.0f, 4.0f), 0.0f, share * g * 5);
        const glm::vec3 normal = glm::dot(hit->normal, up) > 0.3f ? hit->normal : up;
        glm::vec3 side = glm::cross(fwd0, normal);
        if (glm::length(side) < 0.1f) continue;
        side = glm::normalize(side);
        const glm::vec3 fwd = glm::cross(normal, side);
        const glm::vec3 vel = toGlm(bi.GetPointVelocity(o.body, toJolt(hit->point))) - glm::cross(up * spin, hit->point - com);
        const float along = glm::dot(vel, fwd), across = glm::dot(vel, side);
        float push;
        if (in.brake) push = -std::clamp(along * share / dt * 0.5f, -share * 9, share * 9);
        else if (in.gas == 0) push = -along * share * (m.tracks ? 6.0f : 0.5f);
        else push = std::clamp((target - along) * share * 4, -share * power, share * power) * (along * in.gas < 0 ? 1.6f : 1.0f);
        const bool sliding = in.brake && on && !w.steers && !m.tracks;                     // the brake locks the back wheels, so the tail comes round
        glm::vec2 force(push, -across * share / dt * 0.55f);
        const float limit = m.grip * (m.tracks ? 0.5f + 0.5f * road : road) * s.load * (sliding ? 0.6f : 1.0f);
        if (const float f = glm::length(force); f > limit) force *= limit / f;
        const float lift = std::max(0.0f, glm::dot(com - hit->point, up)) * 0.8f;           // acts a little below the middle, so it leans but seldom rolls over
        bi.AddForce(o.body, toJolt(normal * s.load), toJolt(hub));
        bi.AddForce(o.body, toJolt(fwd * force.x + side * force.y), toJolt(hit->point + up * lift));
    }
    if (m.tracks) for (int k = 0; k < 2; ++k) v.run[k] += (fast + (k ? 1 : -1) * spin * 0.95f) * dt;
    if (on && !v.grounded && up.y > 0.2f) {                                                // in the air: it keeps its nose from dropping
        const glm::vec3 w = toGlm(bi.GetAngularVelocity(o.body));
        bi.SetAngularVelocity(o.body, toJolt(w * 0.97f));
    }
    if (on && std::abs(fast) > 2) ram(v, fast);
    if (on && in.gas > 0 && std::abs(fast) < 1.8f && tick_ % 5 == 0) shove(v);
}

// Driving into something that stands. It is broken just before the bumper gets there, and the vehicle pays for it in speed.
// Left to the physics alone, a wall that is about to break would still stop it dead.
void Garage::ram(const Vehicle& v, float fast) {
    const float way = fast > 0 ? 1.0f : -1.0f, v0 = std::abs(fast), mass = physics_.bodyMass(v.frame);
    const glm::vec3 ahead = rotation(v, 1) * glm::vec3(way, 0, 0);
    float left = 0.5f * mass * v0 * v0;
    const float had = left;
    std::vector<ObjectId> met;
    for (int pass = 0; pass < 3; ++pass) {                                                 // what breaks leaves smaller standing pieces, which are next
        bool more = false;
        for (const auto& [id, at] : front(v, way, 0.10f + v0 * Physics::kStep * 1.6f)) {
            if (left < had * 0.05f) break;
            if (std::find(met.begin(), met.end(), id) != met.end() || !destruction_.isStanding(id)) continue;
            met.push_back(id);
            const float weight = physics_.objects()[id].mass;
            destruction_.hit(id, at, ahead, left * 0.6f, std::min(12.0f, v0 * 0.7f));
            if (destruction_.isStanding(id)) continue;                                     // too strong: now it is a crash
            left -= std::min(left * 0.4f, 0.35f * weight * v0 * v0 * 0.5f + 1000);
            more = true;
        }
        if (!more) break;
    }
    Object* o = physics_.get(v.frame);
    if (left == had || !o) return;
    JPH::BodyInterface& bi = physics_.bodies();
    bi.SetLinearVelocity(o->body, bi.GetLinearVelocity(o->body) * std::sqrt(left / had));
    o->damage += (had - left) * 0.25f;
}

// Everything in the way, from just behind the front edge to `reach` ahead of it.
std::vector<std::pair<ObjectId, glm::vec3>> Garage::front(const Vehicle& v, float way, float reach) const {
    const VehicleModel& m = *v.model;
    const float half = (reach + 0.3f) * 0.5f;
    return physics_.inside(place(v, {way * (m.nose.x - 0.3f + half), m.nose.y, 0}, 1), {half, m.face.y, m.face.x}, rotation(v, 1), v.frame);
}

// Leaning against something that stands, with the engine running: whatever is weaker than the push comes loose, and the rest wears down.
void Garage::shove(const Vehicle& v) {
    const glm::vec3 ahead = rotation(v, 1) * glm::vec3(1, 0, 0);
    const float push = physics_.bodyMass(v.frame) * 9.81f * (v.model->tracks ? 1.6f : 0.8f) * (v.boosting ? 1.5f : 1.0f);
    for (const auto& [id, at] : front(v, 1, 0.12f))
        if (destruction_.isStanding(id) && !destruction_.pull(id, ahead, push)) destruction_.hit(id, at, ahead, push * 0.04f, 1.0f);
}
} // namespace fr
