#include "game/garage.h"
#include "physics/land.h"
#include "game/kit.h"
#include "render/carbody.h"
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
        {"Racer body", {0, 0.77f, 0}, {4.4f, 0.44f, 1.90f}, M::Steel, kPaint, 0.013f},
        {"Racer windows", {-0.30f, 1.17f, 0}, {2.2f, 0.36f, 1.56f}, M::Glass, kGlass, 0.04f},
        {"Racer roof", {-0.30f, 1.385f, 0}, {2.0f, 0.07f, 1.50f}, M::Steel, kPaint, 0.08f},
        {"Racer strut", {-1.95f, 1.12f, -0.6f}, {0.10f, 0.26f, 0.05f}, M::Steel, kDark, 0.5f},
        {"Racer strut", {-1.95f, 1.12f, 0.6f}, {0.10f, 0.26f, 0.05f}, M::Steel, kDark, 0.5f},
        {"Racer wing", {-1.98f, 1.275f, 0}, {0.36f, 0.05f, 1.80f}, M::Plastic, kPaint},
        {"Racer light", {2.215f, 0.86f, 0}, {0.04f, 0.13f, 1.7f}, M::Plastic, kLamp},
        {"Racer light", {-2.215f, 0.86f, 0}, {0.04f, 0.13f, 1.7f}, M::Plastic, kRear}},
        axles({1.35f, -1.35f}, 0.83f, 0.34f, 0.24f, 0), {0.62f, 0.05f, 0.02f}, 34, 12, 1.7f, 300e3f, 25, {2.2f, 0.75f, 0}, {0.92f, 0.45f}, {0.75f, 1.15f, 0}, 6.2f, 1.9f});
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
        axles({2.10f, 0.85f, -0.95f, -2.20f}, 0.88f, 0.48f, 0.34f, 0.5f), {0.42f, 0.32f, 0.19f}, 19, 7, 1.2f, 2.5e6f, 60, {3.0f, 1.45f, 0}, {1.15f, 1.10f}, {2.60f, 2.55f, 0}, 9.0f, 3.6f, false, true});
    const glm::vec3 desert(0.42f, 0.32f, 0.19f), grey(0.34f, 0.37f, 0.40f), pale(0.55f, 0.58f, 0.60f);
    using Fly = VehicleModel::Fly;
    {
        VehicleModel v{"Wrecking crane", "Swings a five tonne ball. Click gives it a push", {
            {"Wrecking crane", {0, 0.90f, 0}, {5.0f, 0.80f, 2.00f}, M::Steel, kDark, 0.75f, true},
            {"Track guard", {0, 1.13f, -1.30f}, {5.2f, 0.10f, 0.60f}, M::Steel, kPaint, 0.4f},
            {"Track guard", {0, 1.13f, 1.30f}, {5.2f, 0.10f, 0.60f}, M::Steel, kPaint, 0.4f},
            {"Turntable", {0, 1.45f, 0}, {2.6f, 0.30f, 2.00f}, M::Steel, kDark, 0.6f, true}},
            axles({2.0f, 0.7f, -0.7f, -2.0f}, 1.30f, 0.42f, 0.55f, 99), {0.80f, 0.42f, 0.03f}, 6, 4, 1.3f, 6e6f, 100, {2.6f, 1.1f, 0}, {1.6f, 0.6f}, {0.6f, 3.1f, -1.0f}, 17.0f, 6.5f, true};
        v.crane = true;
        v.mouth = {0, 1.60f, 0};
        m.push_back(v);
    }
    {
        VehicleModel v{"Tank", "Goes through walls, and the gun does the rest", {
            {"Tank", {0, 0.95f, 0}, {6.4f, 0.80f, 2.10f}, M::Steel, kDark, 0.42f, true},
            {"Track guard", {0, 1.25f, -1.45f}, {6.6f, 0.20f, 0.80f}, M::Steel, kPaint, 0.35f, true},
            {"Track guard", {0, 1.25f, 1.45f}, {6.6f, 0.20f, 0.80f}, M::Steel, kPaint, 0.35f, true},
            {"Tank hull", {-0.2f, 1.55f, 0}, {5.6f, 0.40f, 3.20f}, M::Steel, kPaint, 0.25f, true},
            {"Tank nose", {3.40f, 0.95f, 0}, {0.40f, 0.60f, 2.10f}, M::Steel, kPaint, 0.4f, true},
            {"Exhaust", {-3.25f, 1.00f, 0.6f}, {0.10f, 0.30f, 0.50f}, M::Steel, kDark, 0.4f}},
            axles({2.35f, 1.2f, 0.05f, -1.1f, -2.35f}, 1.35f, 0.46f, 0.55f, 99), desert, 15, 7, 1.4f, 14e6f, 120, {3.6f, 1.10f, 0}, {1.75f, 0.75f}, {0.4f, 2.95f, 0}, 10.5f, 4.0f, true};
        v.cannon = true;
        v.mouth = {-0.2f, 2.15f, 0};
        m.push_back(v);
    }
    {
        VehicleModel v{"Helicopter", "{Space} up, {Shift} down. Click fires rockets", {
            {"Helicopter", {-0.2f, 0.80f, 0}, {3.6f, 0.40f, 1.60f}, M::Steel, kPaint, 0.09f, true},
            {"Cabin", {-1.0f, 1.65f, 0}, {2.0f, 1.30f, 1.70f}, M::Steel, kPaint, 0.022f},
            {"Cockpit", {0.85f, 1.60f, 0}, {1.70f, 1.20f, 1.50f}, M::Glass, kGlass, 0.04f},
            {"Nose", {1.90f, 0.85f, 0}, {0.60f, 0.40f, 1.20f}, M::Steel, kPaint, 0.05f},
            {"Engine", {-1.0f, 2.52f, 0}, {1.90f, 0.44f, 1.10f}, M::Steel, kPaint, 0.08f},
            {"Tail boom", {-4.50f, 1.85f, 0}, {5.0f, 0.50f, 0.50f}, M::Steel, kPaint, 0.05f, false, 0, true},
            {"Tail fin", {-6.60f, 2.80f, 0}, {0.80f, 1.40f, 0.12f}, M::Steel, kPaint, 0.10f},
            {"Tail wing", {-5.60f, 1.85f, 0.75f}, {0.60f, 0.08f, 1.00f}, M::Steel, kPaint, 0.2f},
            {"Tail wing", {-5.60f, 1.85f, -0.75f}, {0.60f, 0.08f, 1.00f}, M::Steel, kPaint, 0.2f},
            {"Strut", {0.9f, 0.35f, -0.72f}, {0.10f, 0.50f, 0.10f}, M::Steel, kDark, 0.5f, true},
            {"Strut", {0.9f, 0.35f, 0.72f}, {0.10f, 0.50f, 0.10f}, M::Steel, kDark, 0.5f, true},
            {"Strut", {-1.3f, 0.35f, -0.72f}, {0.10f, 0.50f, 0.10f}, M::Steel, kDark, 0.5f, true},
            {"Strut", {-1.3f, 0.35f, 0.72f}, {0.10f, 0.50f, 0.10f}, M::Steel, kDark, 0.5f, true},
            {"Skid", {-0.1f, 0.05f, -0.72f}, {3.8f, 0.10f, 0.14f}, M::Steel, kDark, 0.5f, true},
            {"Skid", {-0.1f, 0.05f, 0.72f}, {3.8f, 0.10f, 0.14f}, M::Steel, kDark, 0.5f, true},
            {"Rocket pod", {-0.6f, 1.45f, -1.10f}, {1.40f, 0.44f, 0.50f}, M::Steel, kDark, 0.10f},
            {"Rocket pod", {-0.6f, 1.45f, 1.10f}, {1.40f, 0.44f, 0.50f}, M::Steel, kDark, 0.10f}},
            {}, desert, 34, 9, 1.0f, 900e3f, 40, {2.2f, 1.40f, 0}, {0.95f, 0.80f}, {1.0f, 1.85f, 0}, 11.5f, 4.2f};
        v.rockets = true;
        v.fly = Fly::Rotor;
        v.turn = 1.5f;
        v.mouth = {-1.0f, 2.95f, 0};                         // the hub of the rotor
        m.push_back(v);
    }
    // These stand in front of the buildings they belong to.
    const glm::vec3 white(0.84f, 0.84f, 0.82f), red(0.62f, 0.04f, 0.03f), blue(0.05f, 0.14f, 0.40f), yellow(0.80f, 0.50f, 0.04f), flash(0.08f, 0.25f, 0.95f);
    m.push_back({"Police car", "Faster than the other cars", {
        {"Police car", {0, 0.51f, 0}, {4.1f, 0.32f, 1.44f}, M::Steel, kDark, 0.05f, true},
        {"Car body", {0, 0.86f, 0}, {4.5f, 0.38f, 1.84f}, M::Steel, kPaint, 0.015f},
        {"Car windows", {-0.25f, 1.26f, 0}, {2.3f, 0.42f, 1.58f}, M::Glass, kGlass, 0.05f},
        {"Car roof", {-0.25f, 1.51f, 0}, {2.1f, 0.08f, 1.54f}, M::Steel, kPaint, 0.10f},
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
    // The planes of the military base. Wings are three steps wide, each a little further back.
    auto wings = [&](std::vector<VehicleModel::Piece>& p, float x, float y, float body, std::initializer_list<glm::vec3> steps, float fill) {      // steps: chord, thickness, width
        for (float side : {-1.0f, 1.0f}) {
            float z = body, back = x;
            for (glm::vec3 s : steps) {
                p.push_back({"Wing", {back - s.x * 0.5f, y, side * (z + s.z * 0.5f)}, s, M::Steel, kPaint, fill, z == body});
                z += s.z;
                back -= s.z * 0.45f;
            }
        }
    };
    {
        std::vector<VehicleModel::Piece> p{
            {"Bomber", {0, 2.30f, 0}, {11.0f, 1.90f, 1.90f}, M::Steel, kPaint, 0.030f, true, 0, true},
            {"Bomber front", {6.75f, 2.30f, 0}, {2.5f, 1.70f, 1.70f}, M::Steel, kPaint, 0.025f, false, 0, true},
            {"Bomber nose", {8.55f, 2.20f, 0}, {1.1f, 1.10f, 1.10f}, M::Steel, kDark, 0.03f, false, 0, true},
            {"Cockpit", {6.6f, 3.35f, 0}, {1.5f, 0.40f, 1.00f}, M::Glass, kGlass, 0.06f},
            {"Bomber tail", {-7.50f, 2.45f, 0}, {4.0f, 1.30f, 1.30f}, M::Steel, kPaint, 0.025f, false, 0, true},
            {"Tail fin", {-8.30f, 4.50f, 0}, {2.2f, 2.80f, 0.16f}, M::Steel, kPaint, 0.06f},
            {"Tail wing", {-8.50f, 2.45f, 2.00f}, {1.6f, 0.14f, 2.70f}, M::Steel, kPaint, 0.08f},
            {"Tail wing", {-8.50f, 2.45f, -2.00f}, {1.6f, 0.14f, 2.70f}, M::Steel, kPaint, 0.08f}};
        wings(p, 3.4f, 2.45f, 0.95f, {{4.2f, 0.36f, 3.6f}, {3.0f, 0.28f, 3.6f}, {2.0f, 0.20f, 3.4f}}, 0.05f);
        for (float side : {-1.0f, 1.0f}) {
            p.push_back({"Jet engine", {1.7f, 1.79f, side * 3.0f}, {3.0f, 0.96f, 0.96f}, M::Steel, kDark, 0.05f, false, 0, true});
            p.push_back({"Jet engine", {0.2f, 1.86f, side * 6.4f}, {2.6f, 0.90f, 0.90f}, M::Steel, kDark, 0.05f, false, 0, true});
        }
        std::vector<VehicleModel::Wheel> w{{{6.6f, 0.45f, -0.3f}, 0.45f, 0.26f, true}, {{6.6f, 0.45f, 0.3f}, 0.45f, 0.26f, true}};
        for (float x : {-1.6f, -3.1f}) for (float z : {-1.7f, 1.7f}) w.push_back({{x, 0.52f, z}, 0.52f, 0.36f, false});
        VehicleModel v{"Bomber", "Click drops a nuclear bomb", p, w, {0.13f, 0.15f, 0.17f}, 58, 7.5f, 1.2f, 3.5e6f, 140, {9.1f, 2.3f, 0}, {1.0f, 1.0f}, {7.6f, 3.1f, 0}, 25.0f, 8.0f};
        v.nukes = true;
        v.fly = Fly::Wings;
        v.lift = 25;
        v.turn = 0.55f;
        v.mouth = {0.5f, 0.80f, 0};
        m.push_back(v);
    }
    {
        std::vector<VehicleModel::Piece> p{
            {"Fighter jet", {-0.5f, 1.70f, 0}, {7.0f, 1.10f, 1.10f}, M::Steel, kPaint, 0.055f, true},
            {"Jet front", {4.1f, 1.70f, 0}, {2.2f, 0.90f, 0.90f}, M::Steel, kPaint, 0.05f, false, 0, true},
            {"Jet nose", {5.9f, 1.65f, 0}, {1.4f, 0.50f, 0.50f}, M::Steel, kDark, 0.06f, false, 0, true},
            {"Canopy", {2.0f, 2.49f, 0}, {1.9f, 0.48f, 0.70f}, M::Glass, kGlass, 0.06f},
            {"Air intake", {1.2f, 1.60f, 0.80f}, {2.8f, 0.80f, 0.50f}, M::Steel, kPaint, 0.05f},
            {"Air intake", {1.2f, 1.60f, -0.80f}, {2.8f, 0.80f, 0.50f}, M::Steel, kPaint, 0.05f},
            {"Tail fin", {-3.4f, 2.95f, 0.48f}, {1.5f, 1.40f, 0.10f}, M::Steel, kPaint, 0.09f},
            {"Tail fin", {-3.4f, 2.95f, -0.48f}, {1.5f, 1.40f, 0.10f}, M::Steel, kPaint, 0.09f},
            {"Tail wing", {-3.5f, 1.70f, 1.30f}, {1.2f, 0.10f, 1.50f}, M::Steel, kPaint, 0.10f},
            {"Tail wing", {-3.5f, 1.70f, -1.30f}, {1.2f, 0.10f, 1.50f}, M::Steel, kPaint, 0.10f},
            {"Nozzle", {-4.35f, 1.70f, 0}, {0.70f, 0.90f, 0.90f}, M::Steel, kDark, 0.05f, false, 0, true}};
        wings(p, 0.0f, 1.75f, 0.55f, {{2.8f, 0.16f, 1.6f}, {1.8f, 0.12f, 1.5f}}, 0.07f);
        std::vector<VehicleModel::Wheel> w{{{3.6f, 0.34f, 0}, 0.34f, 0.22f, true}, {{-1.2f, 0.40f, -1.1f}, 0.40f, 0.28f, false}, {{-1.2f, 0.40f, 1.1f}, 0.40f, 0.28f, false}};
        VehicleModel v{"Fighter jet", "{Shift} breaks the sound barrier. {R} drops a nuke", p, w, grey, 88, 17, 1.2f, 1.6e6f, 50, {6.6f, 1.7f, 0}, {0.8f, 0.8f}, {2.3f, 2.60f, 0}, 14.5f, 4.6f};
        v.rockets = v.nukes = true;
        v.fly = Fly::Wings;
        v.lift = 30;
        v.turn = 1.05f;
        v.burn = 235;
        v.mouth = {0.5f, 0.75f, 0};
        m.push_back(v);
    }
    {
        // Round, white, and with a row of windows on both sides.
        std::vector<VehicleModel::Piece> p{
            {"Airliner", {0, 3.0f, 0}, {13.0f, 2.9f, 2.9f}, M::Steel, kPaint, 0.016f, true, 0, true},
            {"Airliner front", {7.9f, 3.0f, 0}, {2.8f, 2.7f, 2.7f}, M::Steel, kPaint, 0.016f, false, 0, true},
            {"Airliner nose", {9.95f, 2.88f, 0}, {1.3f, 1.9f, 1.9f}, M::Steel, kPaint, 0.02f, false, 0, true},
            {"Cockpit", {9.75f, 4.04f, 0}, {0.9f, 0.42f, 1.5f}, M::Glass, kGlass, 0.06f},
            {"Airliner tail", {-8.0f, 3.15f, 0}, {3.0f, 2.5f, 2.5f}, M::Steel, kPaint, 0.016f, false, 0, true},
            {"Airliner tail", {-10.7f, 3.40f, 0}, {2.4f, 1.6f, 1.6f}, M::Steel, kPaint, 0.018f, false, 0, true},
            {"Tail fin", {-10.8f, 6.0f, 0}, {2.6f, 3.6f, 0.20f}, M::Steel, {0.05f, 0.20f, 0.46f}, 0.05f},
            {"Tail wing", {-10.8f, 3.6f, 2.35f}, {1.7f, 0.16f, 3.1f}, M::Steel, kPaint, 0.06f},
            {"Tail wing", {-10.8f, 3.6f, -2.35f}, {1.7f, 0.16f, 3.1f}, M::Steel, kPaint, 0.06f}};
        for (float side : {-1.0f, 1.0f}) {
            for (int i = 0; i < 9; ++i) p.push_back({"Cabin window", {-5.6f + 1.4f * static_cast<float>(i), 3.24f, side * 1.47f}, {0.60f, 0.42f, 0.04f}, M::Glass, kGlass, 0.5f});
            p.push_back({"Blue stripe", {0, 2.72f, side * 1.465f}, {12.9f, 0.16f, 0.03f}, M::Plastic, {0.05f, 0.20f, 0.46f}, 0.5f});
            p.push_back({"Cabin door", {7.9f, 3.05f, side * 1.375f}, {0.85f, 1.15f, 0.05f}, M::Steel, {0.62f, 0.66f, 0.70f}, 0.2f});
        }
        wings(p, 2.6f, 2.35f, 1.45f, {{4.0f, 0.40f, 4.0f}, {2.9f, 0.30f, 4.0f}, {1.9f, 0.20f, 3.6f}}, 0.035f);
        for (float side : {-1.0f, 1.0f}) p.push_back({"Jet engine", {1.6f, 1.48f, side * 4.3f}, {2.9f, 1.34f, 1.34f}, M::Steel, kBare, 0.03f, false, 0, true});
        std::vector<VehicleModel::Wheel> w{{{7.6f, 0.45f, -0.3f}, 0.45f, 0.24f, true}, {{7.6f, 0.45f, 0.3f}, 0.45f, 0.24f, true}};
        for (float x : {-0.6f, -1.9f}) for (float z : {-2.3f, 2.3f}) w.push_back({{x, 0.52f, z}, 0.52f, 0.36f, false});
        VehicleModel v{"Airliner", "A passenger plane, white and gentle", p, w, {0.84f, 0.85f, 0.87f}, 60, 6.5f, 1.2f, 3.5e6f, 140, {10.6f, 3.0f, 0}, {1.4f, 1.4f}, {9.3f, 3.9f, 0}, 32.0f, 10.0f};
        v.fly = Fly::Wings;
        v.lift = 26;
        v.turn = 0.50f;
        m.push_back(v);
    }
    {
        // The B-2: one big wing, no tail.
        std::vector<VehicleModel::Piece> p{
            {"B-2 bomber", {0.05f, 1.95f, 0}, {7.0f, 1.60f, 3.60f}, M::Steel, kPaint, 0.025f, true},
            {"B-2 nose", {4.15f, 1.80f, 0}, {1.2f, 0.80f, 2.20f}, M::Steel, kPaint, 0.03f},
            {"B-2 tail", {-4.05f, 1.80f, 0}, {1.2f, 0.50f, 2.00f}, M::Steel, kPaint, 0.03f},
            {"Cockpit", {2.6f, 2.92f, 0}, {1.3f, 0.35f, 1.60f}, M::Glass, kGlass, 0.06f}};
        for (float side : {-1.0f, 1.0f}) {
            p.push_back({"Wing", {-0.40f, 1.85f, side * 3.1f}, {4.6f, 0.60f, 2.6f}, M::Steel, kPaint, 0.04f, true});
            p.push_back({"Wing", {-1.35f, 1.80f, side * 6.3f}, {2.8f, 0.32f, 3.8f}, M::Steel, kPaint, 0.05f});
            p.push_back({"Wing", {-2.75f, 1.80f, side * 10.2f}, {1.9f, 0.18f, 4.0f}, M::Steel, kPaint, 0.05f});
        }
        std::vector<VehicleModel::Wheel> w{{{3.0f, 0.42f, -0.26f}, 0.42f, 0.22f, true}, {{3.0f, 0.42f, 0.26f}, 0.42f, 0.22f, true}};
        for (float x : {-1.1f, -2.3f}) for (float z : {-2.5f, 2.5f}) w.push_back({{x, 0.50f, z}, 0.50f, 0.34f, false});
        for (auto& q : p) { q.at *= kStealthSize; q.size *= kStealthSize; }
        for (auto& q : w) { q.at *= kStealthSize; q.radius *= kStealthSize; q.wide *= kStealthSize; }
        VehicleModel v{"B-2 bomber", "Click drops a nuclear bomb", p, w, {0.075f, 0.082f, 0.095f}, 64, 8, 1.2f, 3.5e6f, 140, {4.7f, 1.7f, 0}, {1.0f, 0.6f}, {3.52f, 2.56f, 0}, 25.0f, 9.0f};
        v.nukes = true;
        v.fly = Fly::Wings;
        v.lift = 25;
        v.turn = 0.62f;
        v.mouth = {0.0f, 0.60f, 0};
        m.push_back(v);
    }
    (void)pale;
    return m;
}
const std::vector<VehicleModel>& models() { static const auto m = makeModels(); return m; }

// These have skins cut to shape: what flies, the tank and the crane.
constexpr VehicleKind kAircraft[] = {VehicleKind::Helicopter, VehicleKind::Bomber, VehicleKind::Jet, VehicleKind::Airliner, VehicleKind::Tank, VehicleKind::Crane, VehicleKind::Stealth};
int airModel(const Piece& p) {                                // 0 for a piece of anything else
    int n = kAirModel;
    for (VehicleKind k : kAircraft) {
        const auto& all = models()[static_cast<size_t>(k)].pieces;
        if (const auto at = std::find_if(all.begin(), all.end(), [&](const Piece& q) { return &q == &p; }); at != all.end()) return n + static_cast<int>(at - all.begin());
        n += static_cast<int>(all.size());
    }
    return 0;
}

const VehicleModel* modelOf(const Object& o) {
    if (o.desc.mat != M::Steel || o.debris) return nullptr;
    for (const VehicleModel& m : models()) if (std::string_view(o.desc.name) == m.pieces[0].name) return &m;
    return nullptr;
}
ObjectDesc describe(const Piece& p, glm::vec3 paint) {
    ObjectDesc o = Kit::desc(p.name, p.at, p.size, p.mat);
    if (p.mat != M::Wood && p.mat != M::Concrete) o.surface = static_cast<int>(Surface::PaintedSmooth);
    const bool lamp = std::string_view(p.name).ends_with(" light");
    if (p.mat == M::Steel) o.surface = static_cast<int>(p.tint.x < 0 || p.tint.x + p.tint.y + p.tint.z > 0.6f ? Surface::Paint : Surface::Trim);
    if (p.mat == M::Glass) o.surface = static_cast<int>(Surface::Pane);
    if (lamp && p.size.z > 1.5f) o.surface = static_cast<int>(Surface::LampBar);
    constexpr std::pair<std::string_view, int> kCoaches[] = {{"Bus side", 1}, {"Ambulance body", 2}, {"Hood", 3}, {"Fire truck body", 4}};      // which wheels, see forward.frag
    for (auto [n, which] : kCoaches) if (n == p.name && (which != 3 || p.size.z < 1.98f)) { o.model = static_cast<int>(CarPart::Coach); o.word = which; }
    if (std::string_view(p.name) == "Cab") {                                                     // doors with windows; the fire truck's reaches down around its front wheels
        o.word = p.size.x > 1.7f ? 5 : p.size.z > 1.6f && p.size.y > 1 ? 6 : 0;
        if (o.word == 5) o.model = static_cast<int>(CarPart::Coach);
    }
    o.tint = p.tint.x < 0 ? paint : p.tint;
    if (const std::string_view n = p.name; n.starts_with("Car ") || n.starts_with("Racer ")) {
        const std::string_view what = n.substr(n.find(' ') + 1);
        const CarPart part = what == "body" ? CarPart::Body : what == "windows" ? CarPart::Glass : what == "roof" ? CarPart::Roof : what != "light" || p.size.z < 1.5f || p.at.y > 0.95f ? CarPart::None : p.at.x > 0 ? CarPart::Lamp : CarPart::TailLamp;
        o.model = static_cast<int>(part);
        if (part == CarPart::Glass) o.surface = -1;                                              // to see through
        if (part == CarPart::Body) o.word = n[0] == 'R' ? 3 : p.size.x > 4.4f ? 2 : 0;          // racing stripes, or the blue band of the police
    }
    if (const int air = airModel(p)) o.model = air;
    o.fill = p.fill;
    o.buoy = p.buoy;
    if (p.round) {
        o.shape = ShapeKind::Cylinder;
        o.size = {p.size.y, p.size.x, p.size.z};
        o.at.rot = glm::angleAxis(1.5707963f, glm::vec3(0, 0, 1));
    }
    return o;
}
const glm::vec3 kBoom(9.0f, 11.5f, 0);                      // the tip of the crane's boom, seen from its turntable
constexpr float kCables[] = {5.5f, 8.0f, 10.6f};
glm::quat yawed(float a) { return glm::angleAxis(a, glm::vec3(0, 1, 0)); }
} // namespace

const VehicleModel& vehicleModel(VehicleKind k) { return models()[static_cast<size_t>(k)]; }
int airPieces() { int n = 0; for (VehicleKind k : kAircraft) n += static_cast<int>(vehicleModel(k).pieces.size()); return n; }
bool flies(int i) { const VehicleKind k = airPiece(i).first; return k != VehicleKind::Tank && k != VehicleKind::Crane; }
std::pair<VehicleKind, int> airPiece(int i) {
    for (VehicleKind k : kAircraft) { const int n = static_cast<int>(vehicleModel(k).pieces.size()); if (i < n) return {k, i}; i -= n; }
    return {VehicleKind::Airliner, 0};
}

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

bool Garage::spawn(VehicleKind kind, glm::vec3 at, float yaw, bool parked) {
    const VehicleModel& m = vehicleModel(kind);
    const glm::quat q = yawed(yaw);
    auto free = [&](glm::vec3 lo, glm::vec3 hi) {
        for (const auto& [id, spot] : physics_.inside(at + q * ((lo + hi) * 0.5f), (hi - lo) * 0.5f, q, kNoObject))
            if (const Object& o = physics_.objects()[id]; !o.desc.dynamic || o.mass > 60) return false;   // it can stand on crumbs, not on much else
        return true;
    };
    glm::vec3 lo(1e9f), hi(-1e9f);
    for (const Piece& p : m.pieces) {
        lo = glm::min(lo, p.at - p.size * 0.5f);
        hi = glm::max(hi, p.at + p.size * 0.5f);
        if (m.fly == VehicleModel::Fly::Wings && !free(p.at - p.size * 0.5f, p.at + p.size * 0.5f)) return false;      // there may be steps under a wing
    }
    if (m.fly != VehicleModel::Fly::Wings && !free(lo, hi)) return false;
    int old = -1, many = 0;
    for (int i = static_cast<int>(vehicles_.size()) - 1; i >= 0; --i) if (!vehicles_[static_cast<size_t>(i)].parked) { ++many; if (i != driving_) old = i; }
    if (!parked && many >= kMaxSpawned && old >= 0) {                                      // the oldest empty one makes room
        drop(static_cast<size_t>(old));
    }
    destruction_.site("Vehicle", at, true);
    std::vector<ObjectId> ids;
    for (const Piece& p : m.pieces) {
        ObjectDesc o = describe(p, m.paint);
        o.at = {at + q * p.at, q * o.at.rot};
        if (p.tough) o.armour = m.armour;
        const ObjectId id = destruction_.part(o);
        if (id == kNoObject) return false;
        for (ObjectId other : ids) destruction_.join(other, id, p.mat == M::Glass ? grip::Putty : kWelded);
        ids.push_back(id);
    }
    Vehicle v;
    v.model = &m;
    v.frame = ids[0];
    v.turn = glm::inverse(describe(m.pieces[0], m.paint).at.rot);
    v.wheels.resize(m.wheels.size());
    v.parked = parked;
    if (m.crane) {
        v.cable = kCables[1];
        ObjectDesc b;
        b.name = "Wrecking ball";
        b.shape = ShapeKind::Sphere;
        b.size = glm::vec3(1.3f);
        b.mat = M::Steel;
        b.fill = 0.6f;                                       // about 5 tonnes
        b.tint = glm::vec3(0.30f);
        const glm::vec3 tip = at + q * (kBoom + glm::vec3(0, m.mouth.y, 0));
        b.at.pos = tip - glm::vec3(0, v.cable + 0.65f, 0);
        v.ball = physics_.add(b);
        if (v.ball != kNoObject) physics_.tie(v.ball, tip, v.cable);
    }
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
        if (there && o->damage < o->desc.armour) {
            if (v.model->fly == VehicleModel::Fly::Rotor) hover(v, on);
            else if (v.model->fly == VehicleModel::Fly::Wings) glide(v, on);
            else drive(v, on);
            if (v.model->crane) swing(v, on);
            ++i;
            continue;
        }
        if (v.ball != kNoObject) physics_.untie(v.ball);
        if (there) {                                                                       // beaten up beyond what it can take
            const glm::vec3 at = o->curr.pos;
            destruction_.remove(v.frame);
            destruction_.explode(at, v.model->fly == VehicleModel::Fly::Wings ? 30.0f : v.model->fly == VehicleModel::Fly::Rotor ? 8.0f : 1.5f, true);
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
    // Far outside the map everything that drives or swims is slowed down, and in the end pushed back.
    if (const glm::vec2 back = land::homeward({o.curr.pos.x, o.curr.pos.z}); on && back != glm::vec2(0) && v.cruise <= 0) {
        const glm::vec3 to(back.x, 0, back.y), now = toGlm(bi.GetLinearVelocity(o.body));
        const float much = glm::length(back), out = std::max(0.0f, -glm::dot(now, to) / much);
        bi.SetLinearVelocity(o.body, toJolt(now + to * (out * 6 + 14 * much) * Physics::kStep));
    }
    const float fast = glm::dot(toGlm(bi.GetLinearVelocity(o.body)), ahead);
    const float most = m.tracks ? 0 : 0.60f / (1 + fast * fast / 90);
    v.steer += std::clamp(-in.steer * most - v.steer, -3.0f * dt, 3.0f * dt);
    const float spin = m.tracks && !in.brake ? -in.steer * 1.2f * (in.gas < 0 ? -1.0f : 1.0f) : 0;       // radians a second, on the spot
    v.boosting = in.boost && in.gas > 0;
    if (m.cannon) {                                                                        // the turret turns to where the driver looks
        const glm::vec3 to = glm::inverse(q) * in.look;
        const float want = on ? std::atan2(-to.z, to.x) : v.aim, up2 = on ? std::asin(std::clamp(to.y, -1.0f, 1.0f)) : v.rise;
        v.aim += std::clamp(std::remainder(want - v.aim, 6.2831853f), -2.6f * dt, 2.6f * dt);
        v.rise += std::clamp(std::clamp(up2, -0.12f, 0.60f) - v.rise, -1.2f * dt, 1.2f * dt);
    }
    const float target = in.gas * (in.gas > 0 ? m.topSpeed * (v.boosting ? 1.45f : 1.0f) : m.fly == VehicleModel::Fly::Wings ? 4.0f : m.topSpeed * 0.45f), power = m.pull * (v.boosting ? 2.0f : 1.0f);
    const bool car = !m.tracks && m.fly == VehicleModel::Fly::No && !m.crane;
    const float kRest = car ? 0.17f : 0.12f, kReach = car ? 0.42f : 0.35f;                 // how far the springs give under its own weight, and where the rays start
    bool slid = false;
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
        const float k = share * g / kRest, c = (car && on ? closing > 0 ? 0.65f : 1.15f : 1.2f) * std::sqrt(k * share);      // soft over a bump, firm on the way back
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
        else {
            const float rev = car ? std::clamp(along / std::max(1.0f, m.topSpeed * (v.boosting ? 1.45f : 1.0f)), 0.0f, 1.0f) : 0;      // an engine pulls hardest when it is slow
            const float engine = power * (car ? 1.3f - 0.4f * rev : 1.0f);
            push = std::clamp((target - along) * share * 4, -share * engine, share * engine) * (along * in.gas < 0 ? 1.6f : 1.0f);
        }
        const bool sliding = in.brake && on && !w.steers && !m.tracks;                     // the brake locks the back wheels, so the tail comes round
        glm::vec2 force(push, -across * share / dt * 0.55f);
        const float limit = m.grip * (m.tracks ? 0.5f + 0.5f * road : road) * s.load * (sliding ? 0.6f : 1.0f);
        // Tyres hold best just before they slip. Once they slide they hold less, until the driver catches it.
        if (const float f = glm::length(force); f > limit) { force *= limit / f * (car && (v.sliding || std::abs(across) > 2.5f) ? 0.80f : 1.0f); slid = slid || std::abs(across) > 1.5f; }
        const float lift = std::max(0.0f, glm::dot(com - hit->point, up)) * (car ? 0.66f : 0.8f);           // acts below the middle, so it leans into its springs but seldom rolls over
        bi.AddForce(o.body, toJolt(normal * s.load), toJolt(hub));
        bi.AddForce(o.body, toJolt(fwd * force.x + side * force.y), toJolt(hit->point + up * lift));
    }
    v.sliding = slid;
    // Hung up on the edge of a crater, with wheels in the air: it claws its way out.
    if (on && physics_.dug && in.gas != 0 && !m.boat && m.fly == VehicleModel::Fly::No && std::abs(fast) < 2.5f && up.y > 0.3f) {
        const float half = m.wheels.empty() ? 1.0f : std::abs(m.wheels[0].at.x) + 0.6f;
        const glm::vec3 c = o.curr.pos;
        bool edge = false;
        for (float s : {-half, 0.0f, half}) edge |= physics_.dug({c.x + ahead.x * s, c.z + ahead.z * s}).has_value();
        if (edge) bi.AddForce(o.body, toJolt((ahead * (in.gas > 0 ? 0.75f : -0.75f) + glm::vec3(0, 0.45f, 0)) * mass * g));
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

// ---------------------------------------------------------------- in the air

void Garage::lift(const Vehicle& v, float height) {
    const Object& o = physics_.objects()[v.frame];
    if (!o.alive) return;
    JPH::BodyInterface& bi = physics_.bodies();
    bi.SetPosition(o.body, bi.GetPosition(o.body) + JPH::Vec3(0, height - o.curr.pos.y, 0), JPH::EActivation::Activate);
    bi.SetLinearVelocity(o.body, JPH::Vec3::sZero());
}
glm::vec3 Garage::velocity(const Vehicle& v) const {
    const Object& o = physics_.objects()[v.frame];
    return o.alive ? toGlm(const_cast<Physics&>(physics_).bodies().GetLinearVelocity(o.body)) : glm::vec3(0);
}
float Garage::height(const Vehicle& v) const {
    const glm::vec3 at = place(v, {0, 0.3f, 0}, 1);
    const auto h = physics_.probe(at, {0, -1, 0}, 300, v.frame);
    return h ? h->distance - 0.3f : std::max(0.0f, at.y);    // beyond the map there is nothing to hit
}

void Garage::turnTo(Vehicle& v, glm::quat want, float quick) {
    glm::quat d = want * glm::inverse(rotation(v, 1));
    if (d.w < 0) d = -d;
    glm::vec3 w = glm::vec3(d.x, d.y, d.z) * 2.0f * quick;
    if (const float l = glm::length(w); l > 3.5f) w *= 3.5f / l;
    physics_.bodies().SetAngularVelocity(physics_.objects()[v.frame].body, toJolt(w));
}

// It was given a speed in the last step. When it has lost much of that by now, it flew into something.
bool Garage::crash(Vehicle& v) {
    const float lost = glm::distance(velocity(v), v.going);
    if (v.going == glm::vec3(0) || lost < 5) return false;
    if (Object* o = physics_.get(v.frame)) o->damage += 0.5f * physics_.bodyMass(v.frame) * lost * lost * 0.6f;
    v.stunned = 25;
    v.going = glm::vec3(0);
    return true;
}

void Garage::hover(Vehicle& v, bool on) {
    constexpr float dt = Physics::kStep;
    JPH::BodyInterface& bi = physics_.bodies();
    const VehicleModel& m = *v.model;
    const Object& o = physics_.objects()[v.frame];
    if (!o.desc.dynamic) return;
    v.power = std::clamp(v.power + (on ? 0.7f : -0.35f) * dt, 0.0f, 1.0f);
    v.rotor = std::fmod(v.rotor + v.power * 24 * dt, 6.2831853f);
    const bool drowned = water && water->depth(o.curr.pos) > 0.4f;
    v.flooded = drowned;
    v.grounded = physics_.probe(place(v, {0, 0.25f, 0}, 1), {0, -1, 0}, 0.45f, v.frame).has_value();
    v.away = false;
    if (on && !bi.IsActive(o.body)) bi.ActivateBody(o.body);
    if (!bi.IsActive(o.body)) return;
    if (crash(v) || v.stunned > 0) { --v.stunned; return; }
    if (v.power < 0.75f || drowned || (v.grounded && !(on && input.brake))) { v.going = glm::vec3(0); v.bank = 0; return; }
    const DriveInput in = on ? input : DriveInput{};
    const glm::vec3 ahead = rotation(v, 1) * glm::vec3(1, 0, 0), now = velocity(v);
    const float yaw = std::atan2(-ahead.z, ahead.x);
    glm::vec3 want = yawed(yaw) * glm::vec3(in.gas * (in.gas > 0 ? m.topSpeed : 16.0f), 0, 0);
    want.y = ((in.brake ? 1.0f : 0.0f) - (in.boost ? 1.0f : 0.0f)) * 11.0f;
    if (!on) want.y = -9;                                    // nobody at the controls
    if (in.boost && !in.brake) want.y = -std::clamp(1.0f + height(v) * 1.1f, 1.5f, 11.0f);             // slower and slower as the ground comes up
    if (o.curr.pos.y > kCeiling) want.y = std::min(want.y, 0.0f);
    if (o.curr.pos.x < kSkyLo.x || o.curr.pos.x > kSkyHi.x || o.curr.pos.z < kSkyLo.y || o.curr.pos.z > kSkyHi.y) {
        v.away = true;
        want += glm::normalize(glm::vec3((kSkyLo.x + kSkyHi.x) * 0.5f - o.curr.pos.x, 0, (kSkyLo.y + kSkyHi.y) * 0.5f - o.curr.pos.z)) * 45.0f;
    }
    glm::vec3 push = want - now;
    if (const float l = glm::length(push), most = 13 * dt; l > most) push *= most / l;
    v.going = now + push;
    bi.SetLinearVelocity(o.body, toJolt(v.going + glm::vec3(0, physics_.settings().gravity * dt, 0)));  // the gravity of this step is made up for
    // It leans into the way it speeds up, as real ones do.
    const float fast = glm::dot(now, ahead);
    const float dive = std::clamp(-0.006f * fast - 0.16f * in.gas, -0.42f, 0.30f), turn = -in.steer * m.turn;
    v.bank += (in.steer * std::clamp(0.10f + std::abs(fast) * 0.014f, 0.0f, 0.5f) - v.bank) * 4 * dt;
    v.cruise = yaw + turn * 0.16f;
    turnTo(v, yawed(v.cruise) * glm::angleAxis(dive, glm::vec3(0, 0, 1)) * glm::angleAxis(v.bank, glm::vec3(1, 0, 0)), 6);
    if (on && std::abs(fast) > 3) ram(v, fast);
}

// A plane rolls on its wheels like a car until it is fast enough. From then on lift, weight, thrust and drag move it, and the
// controls lean and pull it so that it comes round to where the driver looks.
void Garage::glide(Vehicle& v, bool on) {
    constexpr float dt = Physics::kStep;
    JPH::BodyInterface& bi = physics_.bodies();
    const VehicleModel& m = *v.model;
    const Object& o = physics_.objects()[v.frame];
    if (!o.desc.dynamic) return;
    v.power = std::clamp(v.power + (on ? 0.8f : -0.5f) * dt, 0.0f, 1.0f);
    v.away = false;
    const glm::quat q = rotation(v, 1);
    const glm::vec3 ahead = q * glm::vec3(1, 0, 0), now = velocity(v);
    const float speed = glm::length(now), fast = glm::dot(now, ahead);
    const bool flying = v.cruise > 0;
    if (!flying) {
        const DriveInput keep = input;
        if (on) { input.brake = input.gas < 0 && fast > 1; input.boost = false; }            // Space and Shift are for the air
        drive(v, on);
        input = keep;
        if (on && v.grounded && fast > m.lift && (input.look.y > 0.02f || input.brake || fast > m.lift * 1.35f)) { v.cruise = fast; v.going = glm::vec3(0); v.bank = 0; v.throttle = 1; }
        return;
    }
    if (!bi.IsActive(o.body)) { v.cruise = 0; return; }
    if (crash(v) || v.stunned > 0) { v.stalling = false; if (--v.stunned <= 0 && glm::length(velocity(v)) < m.lift * 0.6f) v.cruise = 0; return; }
    const DriveInput in = on ? input : DriveInput{};
    const float room = height(v), g = std::max(1.0f, physics_.settings().gravity), stall = stallSpeed(m);
    // Where the driver wants to go.
    glm::vec3 to = on ? in.look : glm::normalize(glm::vec3(ahead.x, -0.35f, ahead.z));
    to.y = std::clamp(to.y + (in.brake ? 0.55f : 0.0f) - (in.boost && m.burn == 0 ? 0.45f : 0.0f), -0.75f, 0.75f);
    if (o.curr.pos.y > kCeiling) to.y = std::min(to.y, -0.05f);
    if (o.curr.pos.x < kSkyLo.x || o.curr.pos.x > kSkyHi.x || o.curr.pos.z < kSkyLo.y || o.curr.pos.z > kSkyHi.y) {
        v.away = true;
        to = {(kSkyLo.x + kSkyHi.x) * 0.5f - o.curr.pos.x, 0, (kSkyLo.y + kSkyHi.y) * 0.5f - o.curr.pos.z};
        to = glm::normalize(to) + glm::vec3(0, 0.05f, 0);
    }
    const bool slow = speed < stall * 1.38f;
    if (on && room < 14 && slow && to.y < 0) to.y = std::max(to.y, -0.05f - 0.012f * room);  // the last metres of a landing are gentle
    if (on && v.throttle > 0.5f) to.y = std::min(to.y, std::max(0.10f, 0.10f + 1.6f * (speed / m.lift - 1.0f)));      // with the engines on it gathers speed before it climbs steeply
    to = glm::normalize(to);

    // The wings carry what the square of the speed allows. That has to hold the plane up and bend its way round, both at once,
    // and it always points out of the top of the plane: so to turn it has to lean first.
    const glm::vec3 dir = speed > 1 ? now / speed : ahead;
    const glm::vec3 right = glm::normalize(glm::cross(dir, glm::vec3(0, 1, 0)) + ahead * 1e-4f), top = glm::cross(right, dir);
    const float most = std::min({speed * speed / (stall * stall), std::max(std::clamp(m.turn * m.topSpeed / 9.81f, 2.2f, 7.0f), std::min(11.0f, 7.0f * speed / 88 * (speed > m.topSpeed * 1.1f ? 1.0f : 0.0f)))}) * g;
    const float off = std::acos(std::clamp(glm::dot(dir, to), -1.0f, 1.0f));
    glm::vec3 way = to - dir * glm::dot(to, dir);
    way = glm::length(way) > 1e-4f ? glm::normalize(way) : top;
    if (off > 2.6f) way = right * (glm::dot(right, to) < 0 ? -1.0f : 1.0f);                   // straight behind: round, not over
    const float bend = std::min(speed * std::min(m.turn, off * 1.7f), std::sqrt(std::max(0.0f, most * most * 0.95f - g * g * 0.5f)) + 1.0f);
    const float up = glm::dot(way, top) * bend + top.y * g, across = glm::dot(way, right) * bend;
    const float leanMost = std::min(m.turn > 0.9f ? 2.0f : 1.15f, 0.10f + room * 0.07f), quick = m.turn * 2.4f;
    const float lean = std::clamp(std::atan2(across, std::max(up, (m.turn > 0.9f ? -1.0f : 0.45f) * g)), -leanMost, leanMost);
    v.bank += std::clamp((lean - v.bank) * 3.5f, -quick, quick) * dt;
    float carried = std::clamp(up * std::cos(v.bank) + across * std::sin(v.bank), -0.6f * g, most);
    if (const float c = std::cos(v.bank); c > 0.15f) carried = std::min(carried, std::max(up, 0.3f * g) / c);        // a hard turn does not carry it upward
    v.pull = carried / g;
    v.stalling = on && most < 1.06f * g && room > 1.5f;
    // The engines, the air, and the weight, which slows it down on the way up and makes it faster on the way down.
    v.throttle = std::clamp(v.throttle + (on ? in.gas * 0.8f : -1.0f) * dt, 0.0f, 1.0f);
    const float rel = speed / m.topSpeed, mach = speed / kSound;
    // Shift lights the afterburner. The air resists most right at the speed of sound; once through, it gets easier again.
    v.burner = std::clamp(v.burner + (on && in.boost && m.burn > 0 && !v.away ? 2.0f : -2.5f) * dt, 0.0f, 1.0f);
    if (v.burner > 0.5f) v.throttle = std::min(1.0f, v.throttle + 2 * dt);
    const float barrier = m.burn > 0 ? 14 * std::exp(-900 * (mach - 0.99f) * (mach - 0.99f)) : 0;
    const float thrust = v.throttle + v.burner * 2.9f * std::clamp((m.burn - speed) / 20, 0.0f, 1.0f), against = rel < 1 ? rel * rel : 1 + 0.40f * (rel - 1);
    float drive = m.pull * (thrust - against) - barrier - (v.away && rel > 1.1f ? 25.0f : 0.0f) - 0.8f * v.pull * v.pull * stall * stall / std::max(speed * speed, 25.0f) - (in.gas < 0 && speed > stall * 1.1f ? 3.5f : 0.0f);
    const float least = stall * (room < 35 ? 1.14f : 0.94f);                                   // close to the ground the engines help the landing
    if (on && speed < least && dir.y < 0.12f) drive = std::max(drive, (least - speed) * 2 + dir.y * g);
    v.going = now + (dir * drive + (top * std::cos(v.bank) + right * std::sin(v.bank)) * carried - glm::vec3(0, g, 0)) * dt;
    bi.SetLinearVelocity(o.body, toJolt(v.going + glm::vec3(0, physics_.settings().gravity * dt, 0)));
    v.cruise = std::max(speed, 0.1f);
    if (m.burn > 0) {
        const bool was = v.super;
        v.super = mach > (was ? 0.97f : 1.0f);
        if (v.super && !was) { v.trail = o.curr.pos; if (on) boom_ = o.curr.pos; }
        if (v.super && glm::distance(v.trail, o.curr.pos) > 18) { destruction_.boom(v.trail, o.curr.pos, std::max(mach, 1.01f), v.frame); v.trail = o.curr.pos; }
    }
    // The slower it is, the higher the nose has to be for the same lift. Without enough of it the nose drops, and the wings shake.
    const glm::vec3 next = glm::length(v.going) > 1 ? glm::normalize(v.going) : dir;
    float climb = std::asin(std::clamp(next.y, -1.0f, 1.0f)) + (v.stalling ? -0.05f : 0.15f * std::max(0.0f, carried) / std::max(most, 1.0f));
    if (room < 5 && climb < 0.03f) climb = 0.03f;            // the back wheels first
    const float shake = v.stalling ? 0.05f * std::sin(static_cast<float>(tick_) * 0.9f) : barrier > 2 ? 0.02f * std::sin(static_cast<float>(tick_) * 1.3f) : 0;
    turnTo(v, yawed(std::atan2(-next.z, next.x)) * glm::angleAxis(climb, glm::vec3(0, 0, 1)) * glm::angleAxis(v.bank + shake, glm::vec3(1, 0, 0)), 7);
    if (speed < 6 && room < 2.5f) { v.cruise = 0; v.stalling = false; v.throttle = 0; v.going = glm::vec3(0); return; }       // it came to rest somewhere: wheels again
    v.grounded = false;
    for (auto& w : v.wheels) { w.before = w.drop; w.drop = std::max(w.drop - 0.5f * dt, 0.0f); }
    if (room < 0.25f && next.y < 0.02f && std::abs(v.bank) < 0.35f && slow) { v.cruise = 0; v.stalling = false; v.throttle = 0; v.going = glm::vec3(0); return; }          // down
    ram(v, glm::length(v.going));
}

// ---------------------------------------------------------------- the wrecking crane

glm::vec3 Garage::boom() { return kBoom; }
glm::vec3 Garage::boomTip(const Vehicle& v) const {
    return place(v, v.model->mouth, 1) + rotation(v, 1) * yawed(v.aim) * kBoom;
}
float Garage::reel() {
    if (driving_ < 0) return 0;
    Vehicle& v = vehicles_[static_cast<size_t>(driving_)];
    if (!v.model->crane) return 0;
    int i = 0;
    while (i < 3 && std::abs(kCables[i] - v.cable) > 0.1f) ++i;
    v.cable = kCables[(i + 1) % 3];
    if (Object* b = physics_.get(v.ball)) {
        physics_.untie(v.ball);
        const glm::vec3 tip = boomTip(v), way = glm::normalize(b->curr.pos - tip);
        if (glm::distance(b->curr.pos, tip) > v.cable + 0.65f) {                           // wound in: the ball comes up at once, if nothing is in its way
            const glm::vec3 to = tip + way * (v.cable + 0.65f);
            physics_.bodies().SetPosition(b->body, toJolt(to), JPH::EActivation::Activate);
            b->prev.pos = b->curr.pos = to;
        }
        physics_.tie(v.ball, tip, v.cable);
        physics_.bodies().ActivateBody(b->body);
    }
    return v.cable;
}
void Garage::swing(Vehicle& v, bool on) {
    constexpr float dt = Physics::kStep;
    Object* b = physics_.get(v.ball);
    if (!b) { v.ball = kNoObject; return; }
    if (on) {
        const glm::vec3 to = glm::inverse(rotation(v, 1)) * input.look;
        if (std::hypot(to.x, to.z) > 0.2f) v.aim += std::clamp(std::remainder(std::atan2(-to.z, to.x) - v.aim, 6.2831853f), -0.85f * dt, 0.85f * dt);
    }
    const glm::vec3 tip = boomTip(v);
    for (const Physics::Rope& r : physics_.ropes()) if (r.object == v.ball) { if (glm::distance(r.anchor, tip) > 0.004f) physics_.moveAnchor(v.ball, tip); break; }
    if (on && input.swing) {
        glm::vec3 way(input.look.x, 0, input.look.z);
        way = glm::length(way) > 0.1f ? glm::normalize(way) : glm::vec3(1, 0, 0);
        JPH::BodyInterface& bi = physics_.bodies();
        bi.ActivateBody(b->body);
        const float has = glm::dot(toGlm(bi.GetLinearVelocity(b->body)), way);
        bi.AddLinearVelocity(b->body, toJolt(way * std::clamp(13.0f - has, 0.0f, 8.0f)));
    }
}
} // namespace fr
