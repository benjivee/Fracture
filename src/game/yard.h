#pragma once
// Builds the Stage 1 test yard. Calling it again is the "reset environment" feature.
#include "physics/physics.h"

namespace fr {
struct YardInfo {
    glm::vec3 start{-2.5f, 0.1f, 8.5f};                // facing the test building
    float startYaw = 2.06f;
    glm::vec3 building{-14, 0, 15};
};
YardInfo buildYard(Physics& p, bool inDistrict = false);    // in the district it has gates, and no ground of its own
} // namespace fr
