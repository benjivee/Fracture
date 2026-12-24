#pragma once
// The buildings of the Industrial District. Each one is made of real parts that hold each other up, so each
// comes down in its own way. `at` is the middle of the building, at ground level.
#include "destruction/destruction.h"

namespace fr {
void buildFactory(Destruction& d, glm::vec3 at);        // three storeys: concrete columns, steel beams, brick walls
struct WarehouseDoor { ObjectId door, lintel; glm::vec3 slide; };
WarehouseDoor buildWarehouse(Destruction& d, glm::vec3 at, const char* name = "Warehouse");   // a light steel hall under sheet metal
void buildBrickHouse(Destruction& d, const char* name, glm::vec3 at, int longSide, int shortSide, float front = 1, glm::vec3 brick = glm::vec3(1));   // brick walls carry a timber roof
void buildChimney(Destruction& d, glm::vec3 at);        // a 14 m brick stack
void buildBarn(Destruction& d, glm::vec3 at, const char* name = "Timber barn");           // all timber: it burns
void buildWaterTower(Destruction& d, glm::vec3 at);     // a heavy tank on four steel legs
} // namespace fr
