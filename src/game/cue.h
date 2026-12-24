#pragma once
// Something seen or heard for a moment, kept so that a replay can show it again.
#include <glm/glm.hpp>
#include <cstdint>

namespace fr {
struct Cue {
    enum Kind : uint8_t { Puff, Spark, Flash, Flame, Smoke, Note, Hum } kind;
    int what = 0, count = 0;     // Puff: material and crumbs. Note, Hum: which sound
    bool blast = false;
    glm::vec3 at{0}, speed{0};
    float size = 0, life = 0;    // Note, Hum: how loud, and its pitch
    glm::vec4 color{0};          // Note, Hum: its reach, in the first number
};
} // namespace fr
