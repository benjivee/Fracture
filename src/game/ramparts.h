#pragma once
// Everything that is long and divides one place from another: walls, fences, hedges. And the boulders that lie about. All of it breaks.
#include "game/kit.h"

namespace fr {
struct Rampart {
    MaterialId mat = MaterialId::Concrete;
    int surface = -1;
    glm::vec3 tint{1};
    float fill = 1;
    float post = 0;                                          // how thick the posts are that stand between every three pieces
    float rail = 0;                                          // how high the light steel rail on top of it is
    glm::vec3 railTint{0.45f};
};
// `at` is the middle and `size` the full size of the whole length. What would be below the ground is left out.
void buildRampart(Destruction& d, const char* name, glm::vec3 at, glm::vec3 size, const Rampart& look = {});
// Light steel to look through: posts and three rails, `high` metres. Only the longer side of `size` counts.
void buildRailing(Destruction& d, const char* name, glm::vec3 at, glm::vec3 size, float high, glm::vec3 paint);
// A rock that stays where it is, on a slope too, until something breaks it off.
void addBoulder(Kit& k, glm::vec3 at, float size, float turn, int surface, glm::vec3 tint, const char* name = "Boulder");
} // namespace fr
