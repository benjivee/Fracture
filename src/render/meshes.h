#pragma once
#include <glm/glm.hpp>
#include <vector>

namespace fr {
enum class MeshId : int { Box, SoftBox, FlatBox, Sphere, Cylinder, Barrel, Rock, CarBody, CarGlass, CarRoof, CarLamp, CarTail, CarWheel, Leafy, LeafyFar, Needly, NeedlyFar, Fronds, Count };      // the last five: crowns of trees made of many small sheets
struct Vertex { glm::vec3 pos, nrm; };
struct MeshRange { uint32_t firstIndex = 0, indexCount = 0; int32_t vertexOffset = 0; };
struct MeshData {
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    std::vector<MeshRange> ranges;               // one per MeshId, then one per cut piece, then one per BodyPart, per piece of the hills, and one for the moving water
};
MeshData buildMeshes(); // all shapes fit a 1 m cube centred on zero
} // namespace fr
