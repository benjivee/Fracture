#pragma once
// What stands in Red Canyon: a dam, houses of clay, and what grows there.
#include "destruction/destruction.h"

namespace fr {
int buildDam(Destruction& d);                                // across the canyon; returns its number
void buildPowerHouse(Destruction& d, glm::vec3 at);
void buildAdobe(Destruction& d, const char* name, glm::vec3 at, int wide, int deep, int storeys, float front, glm::vec3 clay);
void buildRoadBridge(Destruction& d, const char* name, glm::vec3 at, float span, float floor);      // carries a road that runs along x
void buildRockArch(Destruction& d, glm::vec3 at);            // for a road that runs along x
void addCactus(Destruction& d, glm::vec3 at, float size, int kind);
void addBush(Destruction& d, glm::vec3 at, float size, glm::vec3 leaves);
void addPalm(Destruction& d, glm::vec3 at, float size, int kind);
void addParasol(Destruction& d, glm::vec3 at, glm::vec3 paint);
void addSolarPanel(Destruction& d, glm::vec3 at);
} // namespace fr
