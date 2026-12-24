#pragma once
// One thing to draw. Kept apart from the renderer, so that game code needs no graphics headers.
#include "render/meshes.h"
#include <glm/gtc/quaternion.hpp>

namespace fr {
struct DrawItem {
    MeshId mesh = MeshId::Box;
    int cell = -1;            // draws this cut piece instead of `mesh`
    glm::vec3 pos{0};
    glm::quat rot{1, 0, 0, 0};
    glm::vec3 size{1};
    float bevel = 0;          // rounded edge in metres, boxes only
    int surface = 0;          // texture layer
    glm::vec3 tint{1};
    float metallic = 0;
    float roughness = 1;      // multiplies the texture's own roughness; on signs: which word
    float offset = 0;         // shifts the texture so neighbours differ
    float glow = 0;           // below zero: how brightly the lamps of a room light it
    float wear = 0;           // 0 new, 1 about to break: draws cracks
    bool glass = false;
};
} // namespace fr
