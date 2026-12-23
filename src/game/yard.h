#pragma once
// Builds the Stage 1 test yard. Calling it again is the "reset environment" feature.
#include "physics/physics.h"

namespace fr {
struct YardInfo {
    glm::vec3 start{0, 0.1f, 11};
    float startYaw = 0;
};
YardInfo buildYard(Physics& p);
} // namespace fr
