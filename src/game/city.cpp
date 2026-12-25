// The city east of the Industrial District: eighteen blocks of 44 m between seven avenues and three streets.
// The western nine are the old town, the eastern nine are downtown.
#include "game/city_buildings.h"
#include "game/garage.h"
#include "game/district.h"
#include "game/structures.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kWest = 96, kRoad = 4, kWalk = 6;            // half a road, and half a road with its pavements
constexpr float kAvenues[] = {110, 166, 222, 278, 334, 390, 446}, kStreets[] = {-24, 32, 88};   // middle lines. The one at 32 comes from the district
constexpr float kColumns[] = {138, 194, 250, 306, 362, 418}, kRows[] = {-52, 4, 60};            // middles of the blocks
constexpr int kAsphalt = static_cast<int>(Surface::Asphalt), kDirt = static_cast<int>(Surface::Dirt);
constexpr glm::vec3 kGrass(0.42f, 0.58f, 0.20f);
template <class A> float nearest(const A& lines, float v) { float d = 1e9f; for (float l : lines) d = std::min(d, std::abs(v - l)); return d; }
} // namespace

void District::cityGround() {
    // Cut the city along every kerb, then give each rectangle its use.
    std::vector<float> xs{kWest, kCityHi.x}, zs{kCityLo.y, kCityHi.y};
    for (float a : kAvenues) for (float o : {-kWalk, -kRoad, kRoad, kWalk}) xs.push_back(a + o);
    for (float s : kStreets) for (float o : {-kWalk, -kRoad, kRoad, kWalk}) zs.push_back(s + o);
    std::sort(xs.begin(), xs.end());
    std::sort(zs.begin(), zs.end());
    enum Use { Road, Walk, Plot, Lawn };
    auto use = [&](float x, float z) {
        const float a = nearest(kAvenues, x), s = nearest(kStreets, z);
        if ((x < 104 && z > 26 && z < 38) || (a < kWalk && s < kWalk)) return a < kRoad || s < kRoad ? Road : Walk;
        if (a < kRoad || (s < kRoad && x > 104)) return Road;
        if (a < kWalk || (s < kWalk && x > 104)) return Walk;
        const bool park = (std::abs(x - 194) < 23 && z > 37 && z < 83) || (std::abs(x - 194) < 23 && z < -29 && z > -75);
        return park || x < 104 || z < -74 ? Lawn : Plot;
    };
    for (size_t j = 0; j + 1 < zs.size(); ++j) for (size_t i = 0; i + 1 < xs.size();) {
        if (zs[j + 1] - zs[j] < 0.01f) break;
        const float z = (zs[j] + zs[j + 1]) * 0.5f;
        const Use u = use((xs[i] + xs[i + 1]) * 0.5f, z);
        size_t e = i + 1;
        while (e + 1 < xs.size() && use((xs[e] + xs[e + 1]) * 0.5f, z) == u) ++e;
        const float w = xs[e] - xs[i], top = u == Walk ? 0.12f : u == Lawn ? 0.02f : 0;
        const glm::vec3 tint = u == Road ? glm::vec3(0.62f) : u == Walk ? glm::vec3(1.05f) : u == Lawn ? kGrass : glm::vec3(0.80f, 0.79f, 0.76f);
        fixed("Ground", {xs[i] + w * 0.5f, top - 0.5f, z}, {w, 1, zs[j + 1] - zs[j]}, u == Lawn ? M::Stone : M::Concrete, u == Road ? kAsphalt : u == Lawn ? kDirt : -1, tint);
        i = e;
    }
    for (float a : kAvenues) roads_.push_back({{a - kRoad, kCityLo.y}, {a + kRoad, kCityHi.y}});
    for (float s : kStreets) roads_.push_back({{s == 32 ? kWest : kAvenues[0], s - kRoad}, {kCityHi.x, s + kRoad}});
    // A low wall along the edge, and a skyline behind it that cannot be reached or broken.
    auto wall = [&](glm::vec3 at, glm::vec3 size) { fixed("City wall", at, size, M::Concrete, -1, glm::vec3(0.85f)); };
    for (float z : {kCityLo.y, kCityHi.y}) for (auto [a, b] : {std::pair{kWest, 160.0f}, {172.0f, 272.0f}, {284.0f, 384.0f}, {z > 0 ? 384.0f : 396.0f, kCityHi.x}})      // open where avenues go on
        wall({(a + b) * 0.5f, 1.3f, z}, {b - a, 2.6f, 0.4f});
    wall({kCityHi.x, 1.3f, -27.6f}, {0.4f, 2.6f, 104.8f});  // open where the main street goes on to Frost Peak
    wall({kCityHi.x, 1.3f, 66.6f}, {0.4f, 2.6f, 54.8f});
    wall({kWest, 1.3f, -58}, {0.4f, 2.6f, 44});
    wall({kWest, 1.3f, 86}, {0.4f, 2.6f, 16});
    const glm::vec3 tints[] = {{0.50f, 0.54f, 0.58f}, {0.62f, 0.52f, 0.42f}, {0.44f, 0.50f, 0.54f}, {0.66f, 0.64f, 0.60f}, {0.52f, 0.40f, 0.34f}};
    for (int i = 0; i < 13; ++i) {
        const float x = 112 + 28 * static_cast<float>(i);
        if (x < 355) continue;                               // Harbor Bay is there
        hall({x - 6, 0, 112}, {21, 14 + 8 * static_cast<float>((i * 2) % 5), 18}, tints[(i + 2) % 5]);
    }
    for (int i = 0; i < 6; ++i) if (i != 3) hall({kCityHi.x + 20, 0, -66 + 30 * static_cast<float>(i)}, {20, 24 + 10 * static_cast<float>((i * 2) % 4), 21}, tints[(i + 1) % 5]);
}

void District::cityStreets() {
    auto clear = [](const auto& lines, float v) { return nearest(lines, v) > 9; };
    for (float a : kAvenues) for (float z = kCityLo.y + 3; z < kCityHi.y; z += 7) if (clear(kStreets, z)) line({a, 0.012f, z}, {0.14f, 0.03f, 2.8f});
    for (float s : kStreets) for (float x = s == 32 ? 99.0f : 119.0f; x < kCityHi.x; x += 7) if (clear(kAvenues, x)) line({x, 0.012f, s}, {2.8f, 0.03f, 0.14f});
    for (float a : kAvenues) for (int i = 0; i < 7 && a < kCityHi.x - 10; ++i) {                // crossings on the main street
        const float t = -3.0f + static_cast<float>(i);
        for (float e : {-1.0f, 1.0f}) {
            line({a + e * 6.4f, 0.012f, 32 + t}, {2.4f, 0.03f, 0.5f});
            line({a + t, 0.012f, 32 + e * 6.4f}, {0.5f, 0.03f, 2.4f});
        }
    }
    // Lights and trees. Each stretch of road is a small site, so that damage to one does not make the rest be worked out again.
    for (float a : kAvenues) for (float r : kRows) {
        destruction_.site("Street", {a, 0, r}, true);
        for (float o : {-14.0f, 10.0f}) { addStreetLight(destruction_, {a - 5, 0, r + o}, {1, 0, 0}); if (a < kCityHi.x - 10) addStreetLight(destruction_, {a + 5, 0, r + o + 10}, {-1, 0, 0}); }
    }
    for (float s : kStreets) for (float c : kColumns) {
        destruction_.site("Street", {c, 0, s}, true);
        for (float o : {-14.0f, 10.0f}) {
            if (s == 32 && c == 194 && o < 0) continue;      // the stairs of the footbridge are here
            addStreetLight(destruction_, {c + o, 0, s - 5}, {0, 0, 1});
            addStreetLight(destruction_, {c + o + 8, 0, s + 5}, {0, 0, -1});
        }
        if (s == 32) for (float e : {-1.0f, 1.0f}) addTrafficLight(destruction_, {c + e * 22.8f, 0, 32 + e * 5}, -e);
    }
    const glm::vec3 paints[] = {{0.50f, 0.03f, 0.03f}, {0.04f, 0.12f, 0.32f}, {0.72f, 0.72f, 0.70f}, {0.06f, 0.07f, 0.08f}, {0.75f, 0.45f, 0.04f}, {0.16f, 0.30f, 0.20f}, {0.36f, 0.38f, 0.40f}};
    destruction_.site("Cars", {194, 0, 32}, true);
    int n = 0;
    auto car = [&](float x, float z, bool alongX) { addCar(destruction_, {x, 0.002f, z}, alongX, paints[(n * 5 + n / 7) % 7]); ++n; };
    for (float x : {122.0f, 128.0f, 146.0f, 206.0f, 240.0f, 262.0f}) car(x, 29.1f, true);             // parked along the main street
    for (float x : {134.0f, 152.0f, 204.0f, 210.0f, 246.0f}) car(x, 34.9f, true);
    for (float z : {-14.0f, 0.0f, 14.0f, 52.0f, 70.0f}) car(163.1f, z, false);
    for (float z : {-60.0f, -44.0f, 6.0f, 50.0f}) car(224.9f, z, false);
    for (float x : {181.0f, 201.0f}) car(x, -26.9f, true);
    for (float x : {238.0f, 243.0f, 248.0f, 253.0f}) car(x, -2.0f, false);                            // in the garage
    for (float x : {296.0f, 318.0f, 352.0f, 374.0f, 402.0f, 430.0f}) car(x, 29.1f, true);             // downtown
    for (float x : {326.0f, 346.0f, 378.0f, 408.0f}) car(x, 34.9f, true);
    for (float z : {-6.0f, 12.0f, 56.0f, 74.0f}) car(337.0f, z, false);
    for (float z : {-50.0f, -8.0f, 64.0f}) car(387.1f, z, false);
    destruction_.site("Service vehicles", {306, 0, 32}, true);
    auto parked = [&](VehicleKind k, float x, float z, bool alongX) { addCar(destruction_, {x, 0.002f, z}, alongX, {}, k); };
    for (float x : {290.0f, 296.0f, 302.0f}) parked(VehicleKind::PoliceCar, x, 58.5f, false);          // behind the police station
    parked(VehicleKind::PoliceCar, 306.0f, 34.9f, true);
    parked(VehicleKind::FireTruck, 316.0f, 65.0f, true);
    parked(VehicleKind::FireTruck, 318.0f, 29.0f + 5.9f, true);
    for (float z : {-41.0f, -37.0f}) parked(VehicleKind::Ambulance, 317.0f, z, true);
    parked(VehicleKind::Bus, 362.0f, -27.0f, true);
    parked(VehicleKind::Bus, 340.0f + 22, 29.1f, true);
    parked(VehicleKind::Bus, 418.0f, 34.9f, true);
}

void District::downtown() {
    Destruction& d = destruction_;
    // Along the main street, on its north side.
    buildTower(d, {"Meridian tower", 2, 2, 20, 8, 6.4f, Tower::Glass, {0.20f, 0.34f, 0.46f}, {}, 16}, {306, 0, 12});
    buildTower(d, {"Grand hotel", 4, 2, 7, 6, 6.2f, Tower::Stone, {0.62f, 0.44f, 0.30f}, {}, 0, 1, true}, {306, 0, -11});
    buildTwinTowers(d, {"Twin towers", 2, 2, 12, 5.5f, 6.2f, Tower::Glass, {0.36f, 0.30f, 0.20f}, {}}, {362, 0, 2}, 22, 7);
    buildTrainStation(d, {418, 0, 14}, -1);
    for (float z : {-5.5f, -3.9f}) fixed("Rail", {418, 0.02f, z}, {46, 0.10f, 0.12f}, M::Steel, -1, glm::vec3(0.7f));
    for (int i = 0; i < 30; ++i) line({396.0f + 1.5f * static_cast<float>(i), 0.012f, -4.7f}, {0.3f, 0.03f, 2.6f}, {0.16f, 0.11f, 0.07f});
    addTrain(d, {418, 0.07f, -4.7f}, 3);
    // South of it.
    buildPoliceStation(d, {296, 0, 47});
    buildFireStation(d, {317, 0, 47.5f});
    buildTower(d, {"Crown building", 4, 4, 13, 6, 6.2f, Tower::Stone, {0.66f, 0.60f, 0.50f}, {3}, 14}, {362, 0, 60});
    buildMall(d, {418, 0, 53});
    buildCinema(d, {405, 0, 74}, -1);
    buildTower(d, {"High-rise site", 2, 2, 5, 6, 5.0f, Tower::Bare, {}, {}}, {424, 0, 74});
    buildTowerCrane(d, {435, 0, 74});
    // The north.
    buildHospital(d, {304, 0, -54}, -1);
    buildSchool(d, {362, 0, -42}, -1);
    buildStadium(d, {418, 0, -52});
    fixed("Pitch", {418, -0.48f, -52}, {27, 1, 24.4f}, M::Stone, kDirt, kGrass * 1.1f);
    for (float x : {-12.6f, 0.0f, 12.6f}) line({418 + x, 0.03f, -52}, {0.12f, 0.03f, 23});
    for (float z : {-11.4f, 11.4f}) line({418, 0.03f, -52 + z}, {25.3f, 0.03f, 0.12f});
    for (float x : {-1.0f, 1.0f}) {                          // goals
        ObjectDesc o;
        o.name = "Goal";
        o.mat = M::Plastic;
        o.tint = glm::vec3(0.9f);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.size = {0.8f, 0.12f, 5};
        o.at.pos = {418 + x * 12.2f, 0.09f, -52};
        physics_.add(o);
    }
    line({370, 0.013f, -61}, {15, 0.02f, 11}, {0.30f, 0.13f, 0.07f});                     // the court behind the school
    for (float x : {-7.0f, 0.0f, 7.0f}) line({370 + x, 0.03f, -61}, {0.08f, 0.02f, 10});
    for (float z : {-5.0f, 5.0f}) line({370, 0.03f, -61 + z}, {14, 0.02f, 0.08f});
    d.site("Billboards", {346, 0, 27}, true);
    addBillboard(d, {390 - 9, 0, 40}, 1, {0.05f, 0.36f, 0.26f});
    addBillboard(d, {290, 0, 24.5f}, -1, {0.46f, 0.10f, 0.36f});
}

void District::city() {
    cityGround();
    cityStreets();
    Destruction& d = destruction_;
    const glm::vec3 steel(0.12f, 0.14f, 0.16f);
    // Along the main street, on its north side.
    buildShops(d, "Shops", {138, 0, 20}, 7, {1.0f, 0.92f, 0.85f}, -1);
    buildFrameHouse(d, {"Bank", 3, 3, 4, 4.4f, 0.45f, Facade::Banded, steel, {0.62f, 0.50f, 0.36f}}, {128, 0, -7}, -1);
    buildFlats(d, "Mill flats", {149, 0, -8}, 4, 4, {0.52f, 0.26f, 0.18f});
    buildFrameHouse(d, {"Skyline tower", 3, 3, 8, 5, 0.70f, Facade::Glass, steel, {0.09f, 0.17f, 0.24f}}, {194, 0, 8}, -1);
    buildFrameHouse(d, {"Harbour tower", 2, 2, 10, 5, 0.74f, Facade::Banded, steel, {0.16f, 0.26f, 0.34f}}, {262, 0, 15}, -1);
    buildFrameHouse(d, {"Parking garage", 5, 3, 3, 5, 0.45f, Facade::Barrier, {0.20f, 0.20f, 0.20f}, {0.7f, 0.7f, 0.7f}}, {246, 0, -5}, -1);
    // South of it.
    buildCityHall(d, {138, 0, 67});
    buildClockTower(d, {122, 0, 48});
    buildFlats(d, "Park flats", {241, 0, 50}, 5, 5, {0.20f, 0.36f, 0.40f});
    buildFlats(d, "Garden flats", {259, 0, 73}, 5, 4, {0.62f, 0.44f, 0.14f});
    buildFootbridge(d, {178, 0, 32});
    buildBarn(d, {195.5f, 0, 66.5f});
    // The north.
    buildFlats(d, "North flats", {128, 0, -60}, 4, 5, {0.30f, 0.34f, 0.44f}, -1);
    buildShops(d, "Corner shops", {147, 0, -35}, 4, {0.80f, 0.74f, 0.70f}, -1);
    const glm::vec3 bricks[] = {{1, 0.95f, 0.9f}, {0.85f, 0.75f, 0.68f}, {1.1f, 0.9f, 0.7f}, {0.8f, 0.8f, 0.82f}};
    const char* names[] = {"House 1", "House 2", "House 3", "House 4"};
    for (int i = 0; i < 4; ++i) buildBrickHouse(d, names[i], {i % 2 ? 206 : 182, 0, i / 2 ? -40 : -64}, 6, 4, -1, bricks[i]);
    buildFrameHouse(d, {"Building site", 3, 2, 4, 5, 0.45f, Facade::None, {0.62f, 0.30f, 0.03f}, {}}, {240, 0, -62}, -1);
    buildPetrolStation(d, {262, 0, -40}, -1);

    downtown();

    // Trees and billboards.
    auto trees = [&](const char* name, std::initializer_list<glm::vec2> spots) {
        d.site(name, {spots.begin()->x, 0, spots.begin()->y}, true);
        int n = 0;
        for (glm::vec2 s : spots) { addTree(d, {s.x, 0, s.y}, 1.05f + 0.22f * static_cast<float>((n * 3) % 4), n); ++n; }
    };
    trees("Park", {{176, 42}, {184, 47}, {198, 43}, {211, 46}, {178, 58}, {189, 62}, {204, 57}, {212, 66}, {176, 74}, {186, 78}, {199, 73}, {210, 79}});
    trees("Gardens", {{174, -34}, {194, -36}, {214, -34}, {193, -52}, {175, -52}, {213, -52}, {194, -70}, {173, -71}});
    trees("Square", {{132, 44}, {144, 44}, {154, 46}, {154, 56}, {120, 78}, {156, 78}});
    trees("Plaza", {{176, 20}, {176, 10}, {212, 20}, {212, 10}, {180, -12}, {194, -13}, {208, -12}});
    trees("Downtown", {{290, 26}, {322, 26}, {290, -21}, {322, -21}, {346, 24}, {362, 24}, {378, 24}, {346, -18}, {378, -18}, {344, 41}, {380, 41}, {344, 78}, {380, 78}, {362, 79}});
    trees("School yard", {{342, -70}, {382, -70}, {382, -50}});
    trees("Verge", {{100, 18}, {100, 6}, {100, -8}, {100, -40}, {100, 46}, {100, 60}, {100, 74}});
    d.site("Billboards", {100, 0, 44}, true);
    addBillboard(d, {113 - 9, 0, 41}, -1, {0.75f, 0.30f, 0.04f});
    addBillboard(d, {184, 0, 24}, -1, {0.05f, 0.30f, 0.45f});
    addBillboard(d, {240, 0, -35}, -1, {0.42f, 0.08f, 0.20f});

    // Loose things.
    for (int i = 0; i < 4; ++i) {                            // benches in the park and on the square
        const glm::vec3 at = i < 2 ? glm::vec3(190.0f + 9 * static_cast<float>(i), 0.02f, 52) : glm::vec3(134.0f + 8 * static_cast<float>(i - 2), 0, 50);
        for (float x : {-0.7f, 0.7f}) loose(0, M::Stone, at + glm::vec3(x, 0.182f, 0), 0, 0.6f);
        loose(3, M::Wood, at + glm::vec3(0, 0.363f + 0.027f, 0), 1.5707963f);
    }
    for (int i = 0; i < 3; ++i) pallet({232.0f + 2.0f * static_cast<float>(i), 0, -48}, i == 1 ? 3 : 2);
    for (int i = 0; i < 4; ++i) drum({256.0f + 0.8f * static_cast<float>(i), 0.452f, -50.5f}, true, {0.62f, 0.05f, 0.03f});
    for (int r = 0; r < 3; ++r) for (int i = 0; i < 3; ++i) loose(2, M::Steel, {228.0f, 0.102f + 0.203f * static_cast<float>(r), -52.0f + 0.35f * static_cast<float>(i)});
    const std::vector<Place> city{{"City gate", {100, 0.2f, 32}, -1.5708f}, {"Inside the Bank", {128, 0.2f, -0.5f}, 0, 0, true}, {"Inside the hospital", {304, 0.2f, -56.5f}, 1.3f, 0, true}, {"Tower lift", {310, 0.4f, 12.0f}, 3.14f, 0, true}, {"Tower office", {313, 64.3f, 5}, 2.4f, -0.1f, true}, {"Hotel rooms", {300.2f, 18.9f, -6}, -0.6f, -0.1f, true}, {"Downtown", {282, 0.2f, 32}, -1.45f, 0.22f}, {"Meridian tower", {312, 0.2f, 39}, 0.22f, 0.62f}, {"Twin towers", {362, 0.2f, 40}, 0, 0.45f}, {"Crown building", {350, 0.2f, 33}, -2.76f, 0.50f},
                                  {"Hospital", {300, 0.2f, -27}, 0.10f, 0.12f}, {"School", {347, 0.2f, -28.5f}, -0.78f, 0.08f}, {"Police station", {286, 0.2f, 33}, -2.44f, 0.10f}, {"Fire station", {326, 0.2f, 33}, 2.60f, 0.12f}, {"Stadium", {418, 0.2f, -52}, 1.2f, 0.10f},
                                  {"Train station", {402, 0.2f, 33}, -0.75f, 0.10f}, {"Shopping mall", {404, 0.2f, 34}, -2.60f, 0.08f}, {"Tower crane", {446, 0.2f, 88}, 0.67f, 0.55f},
                                  {"Skyline tower", {210, 0.1f, 41}, 0.45f, 0.30f}, {"Footbridge", {192, 0.2f, 38}, 1.35f, 0.10f}, {"City square", {139, 0.1f, 46}, 3.10f, 0.08f}, {"Clock tower", {142, 0.1f, 41}, 1.92f, 0.30f},
                                  {"Harbour tower", {238, 0.1f, 41}, -0.75f, 0.30f}, {"Park", {193, 0.1f, 55}, 3.1f}, {"Petrol station", {250, 0.2f, -28}, -0.85f}, {"Building site", {226.5f, 0.2f, -46}, -0.70f}, {"Houses", {188, 0.2f, -31}, 0.15f}, {"Garden flats", {243, 0.1f, 62}, -2.15f, 0.12f}};
    places_.insert(places_.begin(), city.begin(), city.end());                             // the game starts at the first one
}
} // namespace fr
