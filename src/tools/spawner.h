#pragma once
// The object spawner: any catalogue shape in any of the eight materials.
#include "physics/physics.h"
#include <span>
#include <string>

namespace fr {
struct SpawnItem {
    const char* name;
    ShapeKind shape;
    glm::vec3 size;
    float fill;
    float uvScale;
};
std::span<const SpawnItem> spawnCatalogue();
std::string objectName(const ObjectDesc& d);
ObjectDesc describe(int item, MaterialId mat, float scale);
// Places the object where the player looks, resting against what the ray hit.
ObjectId spawnAt(Physics& p, int item, MaterialId mat, float scale, glm::vec3 eye, glm::vec3 dir, float yaw);
} // namespace fr
