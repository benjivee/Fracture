#pragma once
// Break patterns: how a solid piece comes apart. Each pattern cuts a shape that fills a 1 m cube (a box, a ball,
// a round bar, a disc or a rock) into convex cells once, at start-up. A real part uses a pattern stretched to its
// own size, so cells share meshes and hulls.
#include "materials/materials.h"
#include "physics/physics.h"
#include <glm/gtc/quaternion.hpp>
#include <vector>

namespace fr {

struct Pattern;
struct Cell {
    std::vector<glm::vec3> points;               // corners, relative to `center`, in a 1 m cube
    std::vector<std::vector<int>> faces;         // corner numbers, anticlockwise from outside
    glm::vec3 center{0};
    float volume = 0;                            // share of the cube
    struct Neighbour { int cell; std::vector<glm::vec3> polygon; };
    std::vector<Neighbour> neighbours;           // shared faces, in cube space
    int mesh = 0;                                // number in the list of all cells
    const Pattern* pieces = nullptr;             // how the cell itself breaks, for cells of round shapes
};
struct Pattern { std::vector<Cell> cells; };

// The pattern for a part, and how to turn it so that its long and thin sides line up.
struct Cut {
    const Pattern* pattern = nullptr;
    glm::quat turn{1, 0, 0, 0};                  // pattern axes to part axes
    glm::vec3 size{1};                           // part size along the pattern's axes
};
Cut chooseCut(MaterialId m, ShapeKind shape, glm::vec3 size, uint32_t seed, bool coarse = false);

const Cell& cellMesh(int mesh);
int cellMeshCount();
glm::vec3 cellExtent(int mesh);                  // full size of the cell's bounding box, in cube space

} // namespace fr
