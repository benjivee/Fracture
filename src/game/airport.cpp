// The airport north of Green Valley: a terminal to walk through, a runway, passenger planes that can be flown, and all the small things
// that stand about at such a place. Every part of it can be broken.
#include "game/city_buildings.h"
#include "game/district.h"
#include "game/garage.h"
#include "game/interiors.h"
#include "game/kit.h"
#include "game/shapes.h"
#include "game/military.h"
#include "game/region_buildings.h"
#include "game/structures.h"
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kWild = static_cast<int>(Surface::Wild), kPaint = static_cast<int>(Surface::PaintedSmooth);
constexpr float kWest = 342, kEast = 716, kNorth = -290, kSouth = -80, kPi = 3.1415927f, kFloor = 0.15f;
constexpr float kRunway0 = -248, kRunway1 = -216, kStrip = -232, kApron0 = -194, kApron1 = -138, kRoad0 = -104, kRoad1 = -94;
constexpr glm::vec3 kTerminal{446, 0, -122};
const glm::vec3 kWhite(0.86f, 0.87f, 0.88f), kDark(0.07f, 0.08f, 0.09f), kYellow(0.80f, 0.52f, 0.04f), kBlue(0.05f, 0.20f, 0.46f), kSteel(0.55f, 0.57f, 0.60f);
float f(int i) { return static_cast<float>(i); }

// ---------------------------------------------------------------- the terminal

constexpr int kBays = 12;                                    // along the building, 7 m each
constexpr float kBay = 7, kDeep = 12, kTall = 6.6f, kCol = 0.36f, kBeam = 0.6f;
bool doorBay(int i) { return i == 2 || i == 9; }

void buildTerminal(Destruction& d, glm::vec3 at) {
    d.site("Airport terminal", at);
    Kit k{d, at, -1};                                        // its front, with the road, is at +z
    const float half = kBays * kBay * 0.5f;
    k.ground({2 * half + 1.2f, 0.6f, 2 * kDeep + 1.2f});
    auto X = [&](int i) { return f(i) * kBay - half; };
    for (int i = 0; i <= kBays; ++i) for (float z : {-kDeep, 0.0f, kDeep}) k.bar("Column", {X(i), kFloor + kTall * 0.5f, z}, {kCol, kTall, kCol}, kWhite);
    for (int i = 0; i <= kBays; ++i) for (float s : {-1.0f, 1.0f}) {
        ObjectDesc o = Kit::desc("Rafter", k.place({X(i), kFloor + kTall - kBeam * 0.5f, s * kDeep * 0.5f}), {0.30f, kBeam, kDeep - kCol}, M::Steel);
        o.fill = 0.16f;
        o.profile = true;
        o.surface = kPaint;
        o.tint = kWhite;
        k.add(o);
    }
    // Glass from the floor to the roof on both long sides, with steel in between; four openings to walk through.
    for (int i = 0; i < kBays; ++i) for (float z : {-kDeep, kDeep}) {
        const float x = X(i) + kBay * 0.5f, wide = kBay - kCol, low = 3.0f, high = kTall - kBeam - low - 0.2f;
        k.bar("Edge beam", {x, kFloor + kTall - kBeam * 0.5f, z}, {wide, kBeam, 0.28f}, kWhite);
        k.bar("Window bar", {x, kFloor + low + 0.1f, z}, {wide, 0.2f, 0.16f}, kWhite);
        for (float s : {-0.25f, 0.25f}) {
            k.part("Window", {x + s * wide, kFloor + low + 0.2f + high * 0.5f, z}, {wide * 0.5f, high, 0.04f}, M::Glass);
            if (!doorBay(i)) k.part("Window", {x + s * wide, kFloor + low * 0.5f, z}, {wide * 0.5f, low, 0.04f}, M::Glass);
        }
    }
    for (float s : {-1.0f, 1.0f}) for (int j = 0; j < 4; ++j) for (int q = 0; q < 2; ++q)
        k.sheet("Wall sheet", {s * half, kFloor + (f(q) + 0.5f) * kTall * 0.5f, (f(j) - 1.5f) * kDeep * 0.5f}, {0.06f, kTall * 0.5f, kDeep * 0.5f - kCol}, {0.72f, 0.75f, 0.78f});
    addRoof(k, Roof::Barrels, {0, kFloor + kTall, 0}, 2 * half, 2 * kDeep + 1.2f, 1.9f, {0.80f, 0.82f, 0.84f}, true, kBays);      // a roof like waves
    // What it says outside, over both doors on the street side, and above the check-in desks.
    auto sign = [&](Sign w, glm::vec3 p, glm::vec3 size, glm::vec3 paint) {
        ObjectDesc o = Kit::desc("Sign", k.place(p), size, M::Steel);
        o.surface = static_cast<int>(Surface::Lettered);
        o.word = static_cast<int>(w);
        o.tint = paint;
        o.fill = 0.035f;
        o.light = 0.3f;
        k.add(o);
    };
    k.bar("Sign beam", {0, kFloor + kTall - 0.15f, -kDeep - 0.5f}, {17, 0.3f, 0.75f}, kWhite);
    sign(Sign::Airport, {0, kFloor + kTall + 1.25f, -kDeep - 0.75f}, {17, 2.5f, 0.24f}, kBlue);
    sign(Sign::Departures, {0, kFloor + 3.65f, -1.0f}, {9, 0.9f, 0.10f}, kDark);
    k.bar("Sign post", {-4.6f, kFloor + 2.05f, -1.0f}, {0.16f, 4.1f, 0.16f}, kSteel);
    k.bar("Sign post", {4.6f, kFloor + 2.05f, -1.0f}, {0.16f, 4.1f, 0.16f}, kSteel);
    // Check-in: eight desks with a scale beside each.
    for (int i = 0; i < 8; ++i) {
        const float x = -10.5f + 3.0f * f(i);
        k.painted("Check-in desk", {x, kFloor + 0.55f, 2.0f}, {1.5f, 1.1f, 0.7f}, M::Wood, i % 2 ? kBlue : kWhite, 0, 0.3f);
        k.painted("Luggage scale", {x + 1.3f, kFloor + 0.15f, 2.0f}, {0.8f, 0.3f, 1.1f}, M::Steel, kSteel, 0, 0.2f);
        k.painted("Screen", {x, kFloor + 1.1f + 0.22f, 1.85f}, {0.55f, 0.44f, 0.05f}, M::Plastic, kDark);
    }
    // Security: gates to walk through, and a table for the bags beside each.
    for (int i = 0; i < 3; ++i) {
        const float x = 18.5f + 4.0f * f(i);
        for (float s : {-0.62f, 0.62f}) k.painted("Security gate", {x + s, kFloor + 1.1f, 0}, {0.14f, 2.2f, 0.7f}, M::Plastic, {0.75f, 0.77f, 0.80f}, 0, 0.3f);
        k.painted("Security gate", {x, kFloor + 2.3f, 0}, {1.38f, 0.2f, 0.7f}, M::Plastic, {0.75f, 0.77f, 0.80f}, 0, 0.3f);
        k.painted("Bag table", {x + 1.75f, kFloor + 0.4f, 0}, {0.9f, 0.8f, 3.2f}, M::Steel, kSteel, 0, 0.06f);
    }
    // A cafe in the corner.
    k.painted("Counter", {-33, kFloor + 0.55f, 6.5f}, {6.0f, 1.1f, 0.8f}, M::Wood, {0.42f, 0.25f, 0.13f}, 0, 0.4f);
    k.painted("Shelf", {-33, kFloor + 1.0f, 10.5f}, {6.0f, 2.0f, 0.5f}, M::Wood, {0.30f, 0.18f, 0.10f}, 0, 0.25f);
}

// Steps on a frame, pushed up to the door of a plane. at: below the door; they climb towards +x.
void addSteps(Destruction& d, glm::vec3 at) {
    Kit k{d, at};
    constexpr int steps = 9;
    constexpr float rise = 0.27f, run = 0.36f;
    k.footing({-1.7f, 0, 0}, {3.6f, 0.5f, 1.9f}, 0.04f);
    for (int i = 0; i < steps; ++i) {
        const float h = rise * f(steps - i);
        k.painted("Step", {-0.24f - run * f(i), 0.04f + h * 0.5f, 0}, {run, h, 1.5f}, M::Steel, i % 2 ? kWhite : kSteel, 0, 0.05f);
    }
    for (float s : {-0.80f, 0.80f}) {
        k.bar("Rail post", {-0.24f - run * (steps - 1), 0.04f + 0.6f, s}, {0.08f, 1.2f, 0.08f}, kYellow);
        k.bar("Rail post", {-0.24f, 0.04f + rise * steps * 0.5f + 0.5f, s}, {0.08f, rise * steps + 1.0f, 0.08f}, kYellow);
    }
}
} // namespace

void District::airport() {
    Destruction& d = destruction_;
    const Soil grass{0, kWild, {0, 0, 1}}, strip{0, kAsphalt, glm::vec3(0.42f)}, apron{0, -1, {0.80f, 0.80f, 0.78f}}, road{0, kAsphalt, glm::vec3(0.62f)};
    pave({kWest, 348, 352, 356, 380, 386, 394, 498, 506, 524, 532, 664, 690, kEast}, {kNorth, kRunway0, kRunway1, kApron0, kApron1, -134, kRoad0, kRoad1, kSouth}, [&](float x, float z) {
        if (z > kRunway0 && z < kRunway1) return x > 348 && x < 690 ? strip : grass;
        if (z > kApron0 && z < kApron1) return x > 348 && x < 664 ? apron : grass;
        if (z > kRunway1 && z < kApron0) return (x > 348 && x < 356) || (x > 524 && x < 532) ? strip : grass;     // the taxiways
        if (z > kRoad0 && z < kRoad1) return x > 348 && x < 664 ? road : grass;
        if (z > kRoad1) return std::abs(x - 390) < 4 || std::abs(x - 502) < 4 ? road : grass;
        if (z > kApron1 && z < kRoad0) return x > 394 && x < 498 ? apron : x > 352 && x < 380 ? road : x > 524 && x < 664 && z < -104 ? apron : grass;
        return grass;
    });
    roads_.push_back({{348, kRunway0}, {690, kRunway1}});
    roads_.push_back({{348, kRoad0}, {664, kRoad1}});
    for (float a : {390.0f, 502.0f}) roads_.push_back({{a - 4, kRoad1}, {a + 4, kSouth}});

    const glm::vec3 white(0.82f), yellow(0.75f, 0.50f, 0.05f);
    for (float x = 374; x < 668; x += 12) line({x, 0.012f, kStrip}, {6, 0.02f, 0.45f}, white);
    for (float z : {kRunway0 + 0.8f, kRunway1 - 0.8f}) line({519, 0.012f, z}, {340, 0.02f, 0.4f}, white);
    for (float x : {355.0f, 683.0f}) for (int i = 0; i < 10; ++i) line({x, 0.012f, -245.5f + 3.0f * f(i)}, {8, 0.02f, 1.3f}, white);
    line({508, 0.012f, -186}, {308, 0.02f, 0.25f}, yellow);
    for (float x : {352.0f, 528.0f}) line({x, 0.012f, -201}, {0.25f, 0.02f, 30}, yellow);
    for (float x = 354; x < 662; x += 7) if (std::abs(x - 390) > 5 && std::abs(x - 502) > 5) line({x, 0.012f, -99}, {2.8f, 0.03f, 0.14f});
    for (float x = 353; x < 381; x += 3) line({x, 0.012f, -113}, {0.12f, 0.02f, 5.2f}, white);                       // the car park
    for (int i = 0; i < 3; ++i) line({406 + 40.0f * f(i), 0.012f, -162}, {0.25f, 0.02f, 40}, yellow);                // where the planes stand
    for (float x : {421.5f, 470.5f}) for (int i = 0; i < 6; ++i) line({x - 4.0f + 1.6f * f(i), 0.012f, -99}, {0.8f, 0.02f, 9}, white);      // across the road to the doors
    // Lamps along the runway.
    for (float x = 354; x < 690; x += 18) for (float z : {kRunway0 - 1.2f, kRunway1 + 1.2f}) {
        DrawItem o;
        o.mesh = MeshId::Cylinder;
        o.pos = {x, 0.10f, z};
        o.size = {0.22f, 0.20f, 0.22f};
        o.surface = kPaint;
        o.tint = {0.95f, 0.88f, 0.60f};
        o.glow = 1.5f;
        paint_.push_back(o);
    }
    auto fence = [&](glm::vec3 at, glm::vec3 size) {
        fixed("Airport fence", at, size, M::Concrete, -1, {0.80f, 0.82f, 0.82f});
        fixed("Airport fence", at + glm::vec3(0, size.y * 0.5f + 0.35f, 0), {std::max(0.08f, size.x - 0.2f), 0.7f, std::max(0.08f, size.z - 0.2f)}, M::Steel, kPaint, glm::vec3(0.45f));
    };
    fence({(kWest + kEast) * 0.5f, 0.6f, kNorth}, {kEast - kWest, 1.4f, 0.24f});
    for (auto [a, b] : {std::pair{kWest, 385.0f}, {395.0f, 497.0f}, {507.0f, kEast}}) fence({(a + b) * 0.5f, 0.6f, kSouth - 0.4f}, {b - a, 1.4f, 0.24f});      // two avenues of the city lead in
    fence({kEast, 0.6f, (kNorth + kSouth) * 0.5f}, {0.24f, 1.4f, kSouth - kNorth});

    buildTerminal(d, kTerminal);
    buildShape(d, ShapeSpec{.name = "Airport tower", .plan = ringShape(8, 1.3f, 4.2f), .levels = 7, .level = 3.6f, .skin = Skin::Glass, .paint = {0.16f, 0.30f, 0.38f}, .frame = {0.78f, 0.80f, 0.82f}, .top = Top::Mast, .wide = [](int l) { return l < 5 ? 1.0f - 0.03f * f(l) : 0.87f + 0.06f * f(l - 4); }, .mast = 3, .heavy = 1.2f}, {514, 0, -116});      // eight sides, narrow in the middle and wide at the top
    buildHangar(d, "Airport hangar", {564, 0, -124}, {0.42f, 0.50f, 0.60f});
    buildHangar(d, "Repair hangar", {600, 0, -124}, {0.60f, 0.60f, 0.58f});
    d.site("Airport fuel", {642, 0, -120});
    for (glm::vec2 p : {glm::vec2(634, -124), {645, -124}}) buildFuelTank(d, {p.x, 0, p.y});
    buildBrickHouse(d, "Fire house", {628, 0, -88}, 8, 5, -1, {1.0f, 0.55f, 0.45f});

    // Inside: rows of seats for those who wait, and luggage everywhere.
    d.site("Waiting room", kTerminal, true);
    {
        Kit k{d, kTerminal};
        for (int i = 0; i < 10; ++i) for (float z : {-6.6f, -9.0f}) {
            const float x = -15.3f + 3.4f * f(i);
            ObjectDesc o = Kit::desc("Seats", k.place({x, kFloor + 0.23f, z}), {2.6f, 0.46f, 0.55f}, M::Plastic);
            o.surface = kPaint;
            o.tint = i % 2 ? kBlue : glm::vec3(0.16f, 0.17f, 0.19f);
            o.fill = 0.12f;
            k.add(o, true);                                  // screwed to the floor
            k.painted("Seats", {x, kFloor + 0.46f + 0.24f, z + 0.24f}, {2.6f, 0.48f, 0.07f}, M::Plastic, i % 2 ? kBlue : glm::vec3(0.16f, 0.17f, 0.19f), 0, 0.3f);
        }
    }
    static const glm::vec3 colours[] = {{0.42f, 0.03f, 0.03f}, {0.05f, 0.11f, 0.24f}, {0.03f, 0.03f, 0.035f}, {0.42f, 0.43f, 0.44f}, {0.72f, 0.72f, 0.70f}, {0.14f, 0.15f, 0.16f}};
    auto suitcase = [&](glm::vec3 p, int i, bool flat = false) {
        ObjectDesc o;
        o.name = "Suitcase";
        o.size = flat ? glm::vec3(0.72f, 0.26f, 0.48f) : glm::vec3(0.48f, 0.72f, 0.26f);
        o.mat = M::Plastic;
        o.fill = 0.12f;
        o.surface = kPaint;
        o.tint = colours[i % 6];
        o.at = {p + glm::vec3(0, o.size.y * 0.5f + 0.01f, 0), glm::angleAxis(0.35f * f(i % 5 - 2), glm::vec3(0, 1, 0))};
        physics_.add(o);
    };
    for (int i = 0; i < 14; ++i) suitcase(kTerminal + glm::vec3(-12.0f + 1.75f * f(i), kFloor, 3.2f + 0.9f * f(i % 3)), i);
    // The baggage belt runs through the middle of the arrivals side, always.
    for (int i = 0; i < 4; ++i) {
        const ObjectId belt = fixed("Baggage belt", kTerminal + glm::vec3(-38.5f + 3.0f * f(i), kFloor + 0.30f, -1.0f), {3.0f, 0.60f, 1.2f}, M::Rubber);
        physics_.setBelt(belt, {i == 3 ? 0.0f : 0.5f, 0, 0});
    }
    for (int i = 0; i < 5; ++i) suitcase(kTerminal + glm::vec3(-39.0f + 1.5f * f(i), kFloor + 0.60f, -1.0f), i + 2, true);
    for (float x : {414.0f, 425.0f, 467.0f, 478.0f}) { d.site("Potted tree", {x, 0, -107.6f}, true); addTree(d, {x, 0, -107.6f}, 0.8f, 2); }

    // Outside: steps at the planes, carts with bags, cars and lights.
    d.site("Boarding steps", {424, 0, -154}, true);
    for (int i = 0; i < 3; ++i) addSteps(d, {406 + 40.0f * f(i) - 1.62f, 0, -173.9f});
    for (int c = 0; c < 2; ++c) for (int w = 0; w < 3; ++w) {
        d.site("Luggage cart", {420 + 40.0f * f(c), 0, -146}, true);
        Kit k{d, {418 + 40.0f * f(c) + 2.7f * f(w), 0, -146}};
        k.footing({0, 0, 0}, {0.3f, 0.4f, 0.3f}, 0.03f);
        k.painted("Luggage cart", {0, 0.03f + 0.22f, 0}, {2.3f, 0.44f, 1.4f}, M::Steel, kYellow, 0, 0.06f);
        for (int i = 0; i < 3; ++i) suitcase({k.c.x - 0.72f + 0.74f * f(i), 0.47f, k.c.z}, w * 3 + i + c, true);
    }
    d.site("Cars", {366, 0, -113}, true);
    for (int i = 0; i < 9; ++i) if (i % 4 != 3) addCar(d, {354.5f + 3.0f * f(i), 0.002f, -113}, false, colours[(i * 2 + 1) % 6]);
    addCar(d, {436, 0.002f, -96.4f}, true, {0.80f, 0.55f, 0.03f});                       // taxis
    addCar(d, {444, 0.002f, -96.4f}, true, {0.80f, 0.55f, 0.03f});
    addCar(d, {480, 0.002f, -96.6f}, true, {0.10f, 0.30f, 0.52f}, VehicleKind::Bus);
    addCar(d, {628, 0.002f, -99}, true, {0.60f, 0.04f, 0.03f}, VehicleKind::FireTruck);
    d.site("Street", {446, 0, -92}, true);
    for (int i = 0; i < 8; ++i) addStreetLight(d, {354 + 42.0f * f(i), 0, -92.6f}, {0, 0, -1});
    d.site("Airport trees", {446, 0, -86}, true);
    for (int i = 0; i < 12; ++i) if (const float x = 348 + 27.0f * f(i); std::abs(x - 390) > 9 && std::abs(x - 502) > 9 && std::abs(x - 628) > 14) addTree(d, {x, 0, -86.0f - 1.5f * f(i % 2)}, 1.1f + 0.14f * f(i % 3), i);

    places_.insert(places_.end(), {{"Airport", {446, 0.2f, -89}, 0.0f, 0.10f}, {"Airport terminal", kTerminal + glm::vec3(-17, 0.3f, 5), -1.1f, 0.0f, true}, {"Passenger planes", {430, 0.2f, -142}, 0.35f, 0.06f},
                                   {"Airport runway", {364, 0.2f, -226}, -1.4f, 0.0f}, {"Airport tower", {528, 0.2f, -142}, 2.6f, 0.22f}});
}

// The planes. All of them can be flown.
void parkPlanes(Garage& g) {
    for (int i = 0; i < 3; ++i) g.spawn(VehicleKind::Airliner, {406 + 40.0f * f(i), 0.02f, -166}, kPi * 0.5f, true);      // their noses towards the runway
    g.spawn(VehicleKind::Airliner, {372, 0.02f, kStrip}, 0, true);                       // ready to go
    g.spawn(VehicleKind::Helicopter, {634, 0.02f, -162}, kPi * 0.5f, true);
}
} // namespace fr
