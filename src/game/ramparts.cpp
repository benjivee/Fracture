#include "game/ramparts.h"
#include <algorithm>
#include <cmath>

namespace fr {
void buildRampart(Destruction& d, const char* name, glm::vec3 at, glm::vec3 size, const Rampart& l) {
    const bool alongX = size.x > size.z;
    const float len = alongX ? size.x : size.z, thick = alongX ? size.z : size.x, top = at.y + size.y * 0.5f, low = std::max(at.y - size.y * 0.5f, 0.0f), high = top - low;
    // Stretches of about eight metres, each of three pieces, with a post at its end. A piece is short enough to lose its hold when the ground goes.
    const int stretches = std::max(1, static_cast<int>(std::round(len / 8.0f))), rows = std::max(1, static_cast<int>(std::round(high / 1.7f)));
    const float stretch = len / static_cast<float>(stretches), piece = (stretch - l.post) / 3, h = high / static_cast<float>(rows);
    auto place = [&](float s, float y) { return alongX ? glm::vec3(at.x + s, y, at.z) : glm::vec3(at.x, y, at.z + s); };
    auto dims = [&](float s, float y, float t) { return alongX ? glm::vec3(s, y, t) : glm::vec3(t, y, s); };
    Kit k{d, {0, 0, 0}};
    auto one = [&](const char* what, float s, float y, glm::vec3 dim, bool ground, MaterialId mat, int surface, glm::vec3 tint, float fill) {
        ObjectDesc o = Kit::desc(what, place(s, y), dim, mat);
        o.surface = surface;
        o.tint = tint;
        o.fill = fill;
        if (ground) k.root(o); else k.add(o);
    };
    for (int i = 0; i < stretches; ++i) {
        const float from = -len * 0.5f + stretch * static_cast<float>(i);
        if (i % 3 == 0) d.site(name, place(from + stretch * 0.5f, 0), true);           // small ones, so that damage to one end does not make the other be worked out again
        for (int q = 0; q < 3; ++q) for (int r = 0; r < rows; ++r)
            one(name, from + piece * (static_cast<float>(q) + 0.5f), low + h * (static_cast<float>(r) + 0.5f), dims(piece, h, thick), r == 0, l.mat, l.surface, l.tint, l.fill);
        if (l.post > 0) one(name, from + stretch - l.post * 0.5f, low + (high + 0.3f) * 0.5f, dims(l.post, high + 0.3f, l.post), true, l.mat, l.surface, l.tint * 0.87f, l.fill);
        if (l.rail > 0) for (int q = 0; q < 3; ++q)
            one("Rail", from + piece * (static_cast<float>(q) + 0.5f), top + l.rail * 0.5f, dims(piece, l.rail, std::max(0.08f, thick - 0.2f)), false, MaterialId::Steel, static_cast<int>(Surface::PaintedSmooth), l.railTint, 0.12f);
    }
}

void buildRailing(Destruction& d, const char* name, glm::vec3 at, glm::vec3 size, float high, glm::vec3 paint) {
    const bool alongX = size.x > size.z;
    const float len = std::max(size.x, size.z);
    const int n = std::max(1, static_cast<int>(std::round(len / 3.0f)));
    const float bay = len / static_cast<float>(n);
    Kit k{d, {0, 0, 0}};
    auto place = [&](float s, float y) { return alongX ? glm::vec3(at.x + s, y, at.z) : glm::vec3(at.x, y, at.z + s); };
    for (int i = 0; i <= n; ++i) {
        const float s = bay * static_cast<float>(i) - len * 0.5f;
        if (i % 8 == 0) d.site(name, place(s, 0), true);
        ObjectDesc o = Kit::desc(name, place(s, high * 0.5f), {0.10f, high + 0.08f, 0.10f}, MaterialId::Steel);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        o.fill = 0.05f;                                      // hollow tubes
        k.root(o);
        if (i) for (float y : {0.28f, 0.61f, 0.94f}) {
            o.at.pos = place(s - bay * 0.5f, high * y);
            o.size = alongX ? glm::vec3(bay - 0.10f, 0.09f, 0.07f) : glm::vec3(0.07f, 0.09f, bay - 0.10f);
            k.add(o);
        }
    }
}

void addBoulder(Kit& k, glm::vec3 at, float size, float turn, int surface, glm::vec3 tint, const char* name) {
    ObjectDesc o = Kit::desc(name, k.place(at), glm::vec3(size), MaterialId::Stone);
    o.shape = ShapeKind::Rock;
    o.surface = surface;
    o.tint = tint;
    o.at.rot = glm::angleAxis(turn, glm::normalize(glm::vec3(0.3f, 1, 0.2f)));
    k.root(o);
}
} // namespace fr
