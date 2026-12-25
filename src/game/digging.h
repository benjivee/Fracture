#pragma once
// Explosions dig holes into the ground that stay. dig.h says where the ground then is; this puts it into the physics.
#include "destruction/destruction.h"
#include "game/water.h"
#include "physics/dig.h"

namespace fr {
class Digging {
public:
    static constexpr size_t kMost = 300;                     // holes in one world
    Digging(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}
    void reset(const std::vector<Water::Pool>& pools);       // call after the world was built
    // Something of so many kilograms went off there. Returns the hole, or nothing when it was too high, too small, or nothing can be dug.
    std::optional<dig::Hole> blast(glm::vec3 at, float kilograms);
    std::optional<dig::Hole> hole(glm::vec2 at, float radius, float depth);
    const dig::Ground& ground() const { return ground_; }
    const dig::Pits& pits() const { return pits_; }
    bool full() const { return pits_.holes().size() >= kMost || tiles_.size() + 30 > static_cast<size_t>(dig::kTiles); }

private:
    void throwOut(const dig::Hole& h);                       // pieces of what lay on top
    void cut(const dig::Hole& h, ObjectId mark);
    Physics& physics_;
    Destruction& destruction_;
    dig::Ground ground_;
    dig::Pits pits_{ground_};
    std::unordered_set<int> tiles_;
    std::vector<ObjectId> hills_;                            // by land::Which
};
// The holes in a world, live or recorded, as the objects that stand for them say.
std::vector<dig::Hole> holesIn(const std::vector<Object>& world);
} // namespace fr
