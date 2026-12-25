#pragma once
// What stands at the foot of Frost Peak and in Red Canyon: chalets, a hotel and a ski lift, a dam, and houses of clay.
#include "destruction/destruction.h"

namespace fr {
int buildDam(Destruction& d);                                // across the canyon; returns its number
void buildPowerHouse(Destruction& d, glm::vec3 at);
void buildAdobe(Destruction& d, const char* name, glm::vec3 at, int wide, int deep, int storeys, float front, glm::vec3 clay);
void buildChalet(Destruction& d, const char* name, glm::vec3 at, float front, glm::vec3 paint, int bays = 3, int storeys = 2);      // stone below, timber above, a steep roof
void buildRoadBridge(Destruction& d, const char* name, glm::vec3 at, float span, float floor);      // carries a road that runs along x
ObjectId buildLiftMast(Destruction& d, glm::vec3 at, float tall);        // returns the arm that carries the rope
void buildRockArch(Destruction& d, glm::vec3 at);            // for a road that runs along x
void addCactus(Destruction& d, glm::vec3 at, float size, int kind);
void addBush(Destruction& d, glm::vec3 at, float size, glm::vec3 leaves);
void addPalm(Destruction& d, glm::vec3 at, float size, int kind);
void addParasol(Destruction& d, glm::vec3 at, glm::vec3 paint);
void addSolarPanel(Destruction& d, glm::vec3 at);
void addSnowman(Destruction& d, glm::vec3 at);
} // namespace fr
