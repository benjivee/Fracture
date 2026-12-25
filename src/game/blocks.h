#pragma once
// What many public buildings of the city are made of: a frame with rooms and stairs, a parapet, a canopy, a lettered board (downtown.cpp).
#include "game/city_buildings.h"
#include "game/interiors.h"
#include "game/kit.h"
#include <functional>
#include <vector>

namespace fr {
struct Block { int nx, nz, storeys; float bay, storey; glm::vec3 wall, frame, pillar; bool brick; int mirrored; std::function<bool(int, int, int)> there = nullptr; };      // there(i, j, storey) leaves bays out; the stairs need the first two at the back   // from storey `mirrored` on the windows are mirror glass
float addBlock(Kit& k, const Block& b, int door, std::vector<Furniture>* inside = nullptr, Item main = Item::Desk);  // returns the height of the roof
void parapet(Kit& k, const Block& b, float h, glm::vec3 paint);      // along the edges of every roof of a block with bays left out
void parapet(Kit& k, float L, float D, float y, float h, glm::vec3 paint, float piece);
void canopy(Kit& k, glm::vec3 at, float L, float D, float high, glm::vec3 paint);
ObjectId sign(Kit& k, Sign word, glm::vec3 at, glm::vec3 size, glm::vec3 paint);
} // namespace fr
