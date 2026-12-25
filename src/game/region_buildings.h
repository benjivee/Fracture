#pragma once
// What stands in Harbor Bay and Green Valley. `at` is the middle, at ground level, unless it says otherwise.
#include "destruction/destruction.h"

namespace fr {
// Harbor Bay
struct Freighter { int site; std::vector<ObjectId> hull; };   // hull: the plates below the water line
Freighter buildFreighter(Destruction& d, glm::vec3 at, float floor);   // along x, stern at -x. at.y: the water; floor: the bottom of the sea
void buildQuayCrane(Destruction& d, const char* name, glm::vec3 at);   // reaches out over the water at +z
void buildLighthouse(Destruction& d, glm::vec3 at);
void buildFuelTank(Destruction& d, glm::vec3 at);             // goes off
void buildPier(Destruction& d, glm::vec3 at, float length, float floor);   // timber, from `at` towards +z
// Green Valley
ObjectId buildWindmill(Destruction& d, glm::vec3 at);         // returns what carries the sails
void buildSilo(Destruction& d, const char* name, glm::vec3 at);
void buildGreenhouse(Destruction& d, const char* name, glm::vec3 at);
void buildChurch(Destruction& d, glm::vec3 at, ObjectId& bell, const char* name = "Village church");   // its tower stands at +x, the door faces -z
void buildCabin(Destruction& d, glm::vec3 at);                // logs
void buildTimberBridge(Destruction& d, glm::vec3 at, float span, float floor);   // carries a road that runs along z
void buildStoneBridge(Destruction& d, glm::vec3 at, float span, float floor);
void addFence(Destruction& d, glm::vec3 from, glm::vec3 to);
void addPine(Destruction& d, glm::vec3 at, float size);
void addWell(Destruction& d, glm::vec3 at);
} // namespace fr
