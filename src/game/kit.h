#pragma once
// Puts building parts in place and fixes each one to what it touches. Parts go in from the ground up,
// which is also the order in which repairs bring them back.
#include "destruction/destruction.h"

namespace fr {
struct Kit {
    Destruction& d;
    glm::vec3 c;                                             // the middle of the building, at ground level
    float front = 1;                                         // -1 turns the building round, so that its front faces +z
    glm::vec3 place(glm::vec3 at) const { return c + turn * glm::vec3(at.x, at.y, at.z * front); }
    glm::vec3 brick{1};                                      // colour of the brickwork
    glm::quat turn{1, 0, 0, 0};                              // around the vertical, for buildings and wings at an angle
    static ObjectDesc desc(const char* name, glm::vec3 at, glm::vec3 size, MaterialId m) {
        ObjectDesc o;
        o.name = name;
        o.size = size;
        o.mat = m;
        o.at.pos = at;
        return o;
    }
    ObjectDesc turned(ObjectDesc o) const { o.at.rot = turn * o.at.rot; return o; }
    // The same kit with its middle and its direction somewhere else.
    Kit at(glm::vec3 mid, float yaw) const { Kit k = *this; k.c = place(mid); k.turn = turn * glm::angleAxis(yaw, glm::vec3(0, 1, 0)); return k; }
    ObjectId add(const ObjectDesc& o, bool anchored = false) {
        const ObjectId id = d.part(turned(o), anchored);
        d.joinTouching(id, true);
        return id;
    }
    // It stands in the ground by itself, like a bush, a boulder or a piece of a garden wall, and breaks like anything else.
    ObjectId root(const ObjectDesc& o) {
        const ObjectId id = d.part(turned(o), true, true);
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
    // The word of a box that is drawn narrower at the top, by these shares of its width at -x, +x, -z and +z. For the physics it stays a box.
    static int slant(float x0, float x1, float z0, float z1) {
        auto k = [](float v) { return static_cast<int>(glm::clamp(v * 16 + 0.5f, 0.0f, 15.0f)); };
        return 65536 | k(x0) | k(x1) << 4 | k(z0) << 8 | k(z1) << 12;
    }
    // The word of a box that is wider at -z than at +z: `more` is what it has more there, as a share of its width. For the wedges of round floors.
    static int wedge(float more) { return 131072 | static_cast<int>(glm::clamp(more, -1.0f, 1.0f) * 127 + 128.5f); }
    // A round part that gets narrower to the top: cones, and domes in courses.
    ObjectId drum(const char* name, glm::vec3 at, float low, float top, float high, MaterialId m, glm::vec3 paint, float fill = 1) {
        ObjectDesc o = desc(name, place(at + glm::vec3(0, high * 0.5f, 0)), {2 * low, high, 2 * low}, m);
        o.shape = ShapeKind::Cylinder;
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        o.fill = fill;
        const float s = (1 - top / low) * 0.5f;
        if (s > 0.01f) o.word = slant(s, s, s, s);
        return add(o);
    }
    // One course of a sloped roof, `top` wide and deep where the next one starts.
    ObjectId course(const char* name, glm::vec3 at, glm::vec3 size, glm::vec2 top, MaterialId m, glm::vec3 paint, float fill = 1) {
        ObjectDesc o = desc(name, place(at), size, m);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        o.fill = fill;
        const float x = (1 - top.x / size.x) * 0.5f, z = (1 - top.y / size.z) * 0.5f;
        o.word = slant(x, x, z, z);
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
