#pragma once
// Puts building parts in place and fixes each one to what it touches. Parts go in from the ground up,
// which is also the order in which repairs bring them back.
#include "destruction/destruction.h"

namespace fr {
struct Kit {
    Destruction& d;
    glm::vec3 c;                                             // the middle of the building, at ground level
    float front = 1;                                         // -1 turns the building round, so that its front faces +z
    glm::vec3 place(glm::vec3 at) const { return c + glm::vec3(at.x, at.y, at.z * front); }
    glm::vec3 brick{1};                                      // colour of the brickwork
    static ObjectDesc desc(const char* name, glm::vec3 at, glm::vec3 size, MaterialId m) {
        ObjectDesc o;
        o.name = name;
        o.size = size;
        o.mat = m;
        o.at.pos = at;
        return o;
    }
    ObjectId add(const ObjectDesc& o, bool anchored = false) {
        const ObjectId id = d.part(o, anchored);
        d.joinTouching(id, true);
        return id;
    }
    ObjectId part(const char* name, glm::vec3 at, glm::vec3 size, MaterialId m) {
        ObjectDesc o = desc(name, place(at), size, m);
        if (m == MaterialId::Brick) o.tint = brick;
        if (m == MaterialId::Stone) o.tint = {1.75f, 1.68f, 1.55f};   // pale, dressed stone
        return add(o);
    }
    ObjectId painted(const char* name, glm::vec3 at, glm::vec3 size, MaterialId m, glm::vec3 paint, float light = 0, float fill = 1) {
        ObjectDesc o = desc(name, place(at), size, m);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        o.light = light;
        o.fill = fill;
        return add(o);
    }
    // A foundation of its own, anywhere. Its top is `top` above the ground.
    ObjectId soil(glm::vec3 at, glm::vec3 size, float top) {      // what a tree stands in
        ObjectDesc o = desc("Foundation", place({at.x, top - size.y * 0.5f, at.z}), size, MaterialId::Concrete);
        o.surface = static_cast<int>(Surface::Wild);
        o.tint = glm::vec3(0);
        return add(o, true);
    }
    ObjectId footing(glm::vec3 at, glm::vec3 size, float top = 0.05f) { return add(desc("Foundation", place({at.x, top - size.y * 0.5f, at.z}), size, MaterialId::Concrete), true); }
    ObjectId ground(glm::vec3 size) { return add(desc("Foundation", c + glm::vec3(0, 0.15f - size.y * 0.5f, 0), size, MaterialId::Concrete), true); }
    ObjectId bar(const char* name, glm::vec3 at, glm::vec3 size, glm::vec3 paint, int inside = 0) {
        ObjectDesc o = desc(name, place(at), size, MaterialId::Steel);
        o.fill = 0.25f;
        o.profile = true;
        o.inside = inside;
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        return add(o);
    }
    ObjectId sheet(const char* name, glm::vec3 at, glm::vec3 size, glm::vec3 paint) {
        ObjectDesc o = desc(name, place(at), size, MaterialId::Steel);
        o.fill = 0.045f;                                     // thin ribbed metal
        o.surface = static_cast<int>(Surface::PaintedMetal);
        o.tint = paint;
        return add(o);
    }
};
} // namespace fr
