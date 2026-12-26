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
    Asphalt, Dirt, PaintedMetal, Hazard, PaintedSmooth, Clay, Fabric, Count,
    Curtain = 16, Punched, Lettered, Water,    // drawn by forward.frag on top of PaintedSmooth: rows of windows, and signs
    Snow, Strata, Flood,                        // also made there: snow, layers of red rock, and water that runs
    Wild,                                       // open ground: grass, paths, sand and snow as climate.h says; the tint holds the least of sand, snow and grass
    Leaves, Needles, Bark, Frond,               // crowns of trees, drawn as sheets of leaves (MeshId::Leafy and what follows), and their stems
    CarBody, CarGlass, CarLamp, CarTail, CarWheel, CarRoof, Paint, Coach, Pane, Trim, LampBar, Net    // cars, see carbody.h; then car paint on anything, sides with holes for wheels, dark panes, bare dark parts, and lamps at both ends of a bar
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

// How a material fails.
enum class Breaks { Chunks, Bends, Splinters, Bricks, Shards, Cracks, Squashes };

struct Strength {
    Breaks breaks;
    float stiffness;    // GPa (Young's modulus)
    float tension;      // MPa the material can take when pulled
    float compression;  // MPa when pushed
    float shear;        // MPa when cut sideways
    float bending;      // MPa at the outer face of a bent part
    float toughness;    // joules of impact per cubic metre before it breaks
    float parting;      // joules per square metre to tear a connection of this material apart
};
const Strength& strength(MaterialId id);

} // namespace fr
