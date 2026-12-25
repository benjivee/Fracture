#pragma once
// The buildings of the city, and the smaller things that stand in its streets. `at` is the middle of the building,
// at ground level. `front` = -1 turns a building round so that its front faces +z.
#include "destruction/destruction.h"

namespace fr {
enum class Facade { Glass, Banded, Barrier, None };
struct FrameSpec {
    const char* name;
    int nx, nz, storeys;                                     // bays along x and z, and floors
    float bay, col;                                          // metres between columns, and how thick they are
    Facade facade;
    glm::vec3 steel, panel;
};
void buildFrameHouse(Destruction& d, const FrameSpec& s, glm::vec3 at, float front = 1);   // columns, beams and floors: towers, garage, building site
void buildFlats(Destruction& d, const char* name, glm::vec3 at, int cells, int storeys, glm::vec3 paint, float front = 1);   // concrete walls carry the floors
void buildShops(Destruction& d, const char* name, glm::vec3 at, int units, glm::vec3 brick, float front = 1);
void buildCityHall(Destruction& d, glm::vec3 at, float front = 1);
void buildClockTower(Destruction& d, glm::vec3 at);
void buildPetrolStation(Destruction& d, glm::vec3 at, float front = 1);      // the pumps explode
void buildFootbridge(Destruction& d, glm::vec3 at);          // crosses a road that runs along x

// The high buildings and public buildings of downtown (downtown.cpp).
enum class Sign { None, Hospital, School, Police, Fire, Station, Mall, Cinema, Hotel, Stadium, Airport, Departures, Museum, Theater, Casino, Pool, Food };   // words the shader can write
enum class Tower { Glass, Stone, Bare };
struct TowerSpec {
    const char* name;
    int nx, nz, levels;                                      // bays, and levels of two storeys each
    float bay, level;                                        // metres
    Tower style;
    glm::vec3 paint;
    std::vector<int> steps;                                  // from these levels on it is a bay narrower on every side
    float mast = 0, heavy = 1;                               // height of the mast on top; how thick the columns are for their load
    bool beds = false;                                       // a hotel: bedrooms in place of offices
};
void buildTower(Destruction& d, const TowerSpec& s, glm::vec3 at);
void buildTwinTowers(Destruction& d, const TowerSpec& s, glm::vec3 at, float apart, int bridge);
void buildHospital(Destruction& d, glm::vec3 at, float front = 1);
void buildSchool(Destruction& d, glm::vec3 at, float front = 1);
void buildPoliceStation(Destruction& d, glm::vec3 at, float front = 1);
void buildFireStation(Destruction& d, glm::vec3 at, float front = 1);
void buildMall(Destruction& d, glm::vec3 at, float front = 1);
void buildCinema(Destruction& d, glm::vec3 at, float front = 1);
void buildTrainStation(Destruction& d, glm::vec3 at, float front = 1);
void buildStadium(Destruction& d, glm::vec3 at);
void buildTowerCrane(Destruction& d, glm::vec3 at);
void addTrain(Destruction& d, glm::vec3 at, int cars);

// Street furniture. Start a small site first; these add to it.
void addStreetLight(Destruction& d, glm::vec3 at, glm::vec3 arm);
void addTrafficLight(Destruction& d, glm::vec3 at, float front);
void addTree(Destruction& d, glm::vec3 at, float size, int kind);
void addBillboard(Destruction& d, glm::vec3 at, float front, glm::vec3 paint);
} // namespace fr
