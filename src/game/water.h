#pragma once
// Water: still pools with a flat surface. Things float or sink by their weight, are slowed down, and fires go out.
#include "destruction/fire.h"

namespace fr {
class Water {
public:
    struct Pool { glm::vec2 lo, hi; float level; };          // x and z of two corners, and the height of the surface
    struct Splash { glm::vec3 at; float size; };             // size: 0 a pebble, 1 a car
    Water(Physics& p, Fire& f) : physics_(p), fire_(f) {}
    void clear() { pools_.clear(); in_.clear(); splashes_.clear(); }
    void add(const Pool& p) { pools_.push_back(p); }
    const std::vector<Pool>& pools() const { return pools_; }
    std::optional<float> level(glm::vec3 at) const;          // of the water at this spot, whether or not `at` is under it
    float depth(glm::vec3 at) const { const auto l = level(at); return l ? *l - at.y : 0; }   // above 0: under water
    void step();                                             // one fixed physics step, before the physics
    std::vector<Splash> takeSplashes() { return std::exchange(splashes_, {}); }

private:
    Physics& physics_;
    Fire& fire_;
    std::vector<Pool> pools_;
    std::unordered_map<ObjectId, int> in_;                   // what is in the water, and when it was last seen there
    std::vector<Splash> splashes_;
    int tick_ = 0;
};
} // namespace fr
