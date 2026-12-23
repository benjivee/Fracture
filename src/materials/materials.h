#pragma once
// The eight FRACTURE materials. Everything that behaves "like steel" or "like wood"
// reads its numbers from this table.
#include <glm/glm.hpp>

namespace fr {

enum class MaterialId : int { Concrete, Steel, Wood, Brick, Glass, Stone, Plastic, Rubber, Count };
constexpr int kMaterialCount = static_cast<int>(MaterialId::Count);

// Texture layers in the generated material atlas. The first eight match MaterialId.
enum class Surface : int {
    Concrete, Steel, Wood, Brick, Glass, Stone, Plastic, Rubber,
    Asphalt, Dirt, PaintedMetal, Hazard, PaintedSmooth, Clay, Fabric, Count
};

struct Material {
    const char* name;
    float density;      // kg per cubic metre
    float friction;     // 0 = ice, 1 = very grippy
    float restitution;  // 0 = dead stop, 1 = perfect bounce
    float metallic;     // rendering
    float bevel;        // rounded edge size in metres, rendering
    glm::vec3 tint;     // rendering
};

const Material& material(MaterialId id);

} // namespace fr
