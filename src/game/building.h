#pragma once
// The Stage 2 test building: two storeys on a grid of nine columns, with floors, brick walls and windows.
#include "destruction/destruction.h"

namespace fr {
struct Building {
    static constexpr float kBay = 4, kColumn = 0.35f, kStorey = 2.9f, kBase = 0.15f;
    glm::vec3 centre{0};
    ObjectId columns[2][3][3];                   // storey, x, z
    ObjectId beamsX[2][2][3], beamsZ[2][3][2];   // storey, then the bay it spans and the line it is on
    ObjectId floors[2][2][2];
    std::vector<ObjectId> bricks, panes;
};
Building buildTwoStorey(Destruction& d, glm::vec3 centre);
} // namespace fr
