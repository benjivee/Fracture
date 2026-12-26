#pragma once
// Builds the Stage 1 test yard. Calling it again is the "reset environment" feature.
#include "destruction/destruction.h"

namespace fr {
struct YardInfo {
    glm::vec3 start{-2.5f, 0.1f, 8.5f};                // facing the test building
    float startYaw = 2.06f;
    glm::vec3 building{-14, 0, 15};
    ObjectId beam = kNoObject, ball = kNoObject;       // the steel ball, and what it hangs from
};
// In the district, which is when there is a `d`, it has gates, no ground of its own, and everything in it can be broken.
YardInfo buildYard(Physics& p, Destruction* d = nullptr);
} // namespace fr
