#pragma once
// What stands on the Military Base. `at` is the middle, at ground level. The front faces -z, or +z when `front` is -1.
#include "destruction/destruction.h"

namespace fr {
class Garage;
struct Kit;
void buildHangar(Destruction& d, const char* name, glm::vec3 at, glm::vec3 paint, float front = 1);
void buildControlTower(Destruction& d, glm::vec3 at, const char* name = "Control tower");
void buildBunker(Destruction& d, const char* name, glm::vec3 at, float front = 1);
void buildGuardTower(Destruction& d, const char* name, glm::vec3 at);
void buildNet(Destruction& d, const char* name, glm::vec3 at, float half, float tall, int bays, float bay);      // camouflage on poles, 2 * half wide
void addBoulder(Kit& k, glm::vec3 at, float size, float turn, int surface, glm::vec3 tint, glm::vec3 to = {0, -1, 0});      // a rock that stays where it is until something breaks it off
ObjectId buildRadar(Destruction& d, glm::vec3 at);           // returns what carries the dish
void addNuke(Physics& p, glm::vec3 at);                      // a nuclear bomb lying on the floor. A hard knock sets it off
void parkPlanes(Garage& g);                                  // at the airport
void parkMilitary(Garage& g);                                // tanks, helicopters, planes and the crane
} // namespace fr
