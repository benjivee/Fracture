#pragma once
// One frame of player input, separate from the devices it came from.
#include "player/player.h"

namespace fr {
struct Input {
    MoveInput move;
    glm::vec2 look{0};          // radians
    float wheel = 0;
    bool rotateHeld = false;
    // True only on the frame the key goes down:
    bool grab = false, throwIt = false, view = false, spawn = false, remove = false;
    bool slow = false, reset = false, menu = false, stats = false;
    int shape = 0;                               // next or previous shape to spawn
    int materialKey = -1;
};
} // namespace fr
