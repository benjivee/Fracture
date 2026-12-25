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
struct RowLook {                                             // what makes one row of flats or shops different from the next
    float bend = 0;                                          // radians from one end to the other
    float shift = 0;                                         // every second house stands this much further back
    std::vector<int> less;                                   // so many storeys fewer, for each house
    int roof = 0;                                            // see Roof in shapes.h
    float high = 1.8f;                                       // and how high it is
    glm::vec3 tiles{0.30f, 0.12f, 0.08f};
};
void buildFlats(Destruction& d, const char* name, glm::vec3 at, int cells, int storeys, glm::vec3 paint, float front = 1, const RowLook& look = {});   // concrete walls carry the floors
void buildShops(Destruction& d, const char* name, glm::vec3 at, int units, glm::vec3 brick, float front = 1, const RowLook& look = {});
void buildCityHall(Destruction& d, glm::vec3 at, float front = 1);
void buildClockTower(Destruction& d, glm::vec3 at);
void buildPetrolStation(Destruction& d, glm::vec3 at, float front = 1, int look = 0);      // the pumps explode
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
struct TwinSpec { const char* name; int sides; float outer, inner; int levels; float level; glm::vec3 paint; };
void buildTwinTowers(Destruction& d, const TwinSpec& s, glm::vec3 at, float apart, int bridge);      // two round towers and a bridge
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
