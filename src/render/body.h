#pragma once
// The shapes a person is made of. Every part is a stack of soft ovals, so that it has a waist, a calf or a chin instead of being a box.
#include "render/meshes.h"

namespace fr {
enum class BodyPart : int { Chest, Hips, Thigh, Shin, Shoe, Sole, Sleeve, Arm, Hand, Neck, Head, Hair, Count };
void bodyMesh(BodyPart part, std::vector<Vertex>& v, std::vector<uint32_t>& ix);     // in metres, each around its own joint
} // namespace fr
