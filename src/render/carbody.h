#pragma once
// The shapes of an ordinary car: painted body with its wheel arches, windows, roof with pillars, lamps and wheels.
// Each fits the box that the physics knows for that part, stretched to its size, with the front of the car at +x. Wheels turn around y.
#include "render/meshes.h"

namespace fr {
enum class CarPart : int { None, Body, Glass, Roof, Lamp, TailLamp, Wheel, Coach };       // Coach: the side of a bus or van, a box with holes for the wheels cut by the shader
void carMesh(CarPart part, std::vector<Vertex>& v, std::vector<uint32_t>& ix);
} // namespace fr
