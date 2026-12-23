#pragma once
// The building tool: places structural parts that snap to each other and really carry load.
#include "destruction/destruction.h"
#include "tools/grabber.h"

namespace fr {
class Builder {
public:
    enum Piece : int { Column, Beam, Floor, Wall, Count };
    static constexpr const char* kNames[] = {"Column", "Beam", "Floor", "Wall"};
    static constexpr float kReach = 9;
    Builder(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}

    struct Ghost { ObjectDesc desc; bool onGround = false; const char* problem = nullptr; };   // problem: why it cannot go here
    std::optional<Ghost> ghost(const Aim& aim, MaterialId m, glm::vec3 feet) const;
    ObjectId place(const Ghost& g) { return destruction_.build(g.desc, g.onGround); }

    int piece = Column;
    bool turned = false;

private:
    Physics& physics_;
    Destruction& destruction_;
};
} // namespace fr
