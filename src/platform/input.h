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
    bool replay = false, map = false, picker = false, board = false, turn = false, detonate = false, use = false;    // use: the throw key is held down
    int shape = 0;                               // next or previous shape to spawn
    int toolKey = -1;
};
} // namespace fr
