#pragma once
// What a building looks like from straight above, for the maps: its real outline, worked out from the parts it was built of.
#include "destruction/destruction.h"
#include <array>
#include <memory>
#include <vector>

namespace fr {
struct Outline {
    std::vector<std::vector<glm::vec2>> loops;               // round each piece of it, and round each courtyard
    std::vector<std::array<glm::vec2, 4>> bands;             // the same area cut into strips, ready to be filled
    std::shared_ptr<const Outline> tower;                     // the upper half of something high, if it is slimmer than its foot
    bool has(glm::vec2 p) const;
    float area() const;
};
// One for every site. Street furniture, cars and what is not planned stay empty.
std::vector<Outline> outlinesOf(const Destruction& d);
} // namespace fr
