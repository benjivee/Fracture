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

// Street furniture. Start a small site first; these add to it.
void addStreetLight(Destruction& d, glm::vec3 at, glm::vec3 arm);
void addTrafficLight(Destruction& d, glm::vec3 at, float front);
void addTree(Destruction& d, glm::vec3 at, float size, int kind);
void addBillboard(Destruction& d, glm::vec3 at, float front, glm::vec3 paint);
void addCar(Destruction& d, glm::vec3 at, bool alongX, glm::vec3 paint);
} // namespace fr
