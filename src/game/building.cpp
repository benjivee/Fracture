#include "game/building.h"

namespace fr {
Building buildTwoStorey(Destruction& d, glm::vec3 c) {
    using M = MaterialId;
    constexpr float bay = Building::kBay, col = Building::kColumn, base = Building::kBase;
    constexpr float slab = 0.2f, tall = Building::kStorey - slab, deep = 0.30f, wide = 0.16f, thick = 0.10f;
    constexpr int paint = static_cast<int>(Surface::PaintedSmooth);
    Building b;
    b.centre = c;
    auto part = [&](const char* name, glm::vec3 at, glm::vec3 size, M m, bool anchored = false) {
        ObjectDesc o;
        o.name = name;
        o.size = size;
        o.mat = m;
        o.at.pos = c + at;
        if (m == M::Steel) { o.fill = 0.25f; o.profile = true; o.surface = paint; o.tint = {0.62f, 0.13f, 0.06f}; }
        return d.part(o, anchored);
    };
    auto line = [&](int i) { return static_cast<float>(i - 1) * bay; };          // -4, 0, 4
    const ObjectId ground = part("Foundation", {0, base - 0.25f, 0}, {9, 0.5f, 9}, M::Concrete, true);

    for (int s = 0; s < 2; ++s) {
        const float y = base + Building::kStorey * static_cast<float>(s), top = y + tall;
        for (int i = 0; i < 3; ++i) for (int k = 0; k < 3; ++k) {
            const ObjectId q = b.columns[s][i][k] = part("Column", {line(i), y + tall * 0.5f, line(k)}, {col, tall, col}, M::Concrete);
            if (s == 0) d.join(q, ground, grip::Cast);
            else for (int fx = 0; fx < 2; ++fx) for (int fz = 0; fz < 2; ++fz) d.join(q, b.floors[0][fx][fz], grip::Cast);
        }
        for (int i = 0; i < 2; ++i) for (int k = 0; k < 3; ++k) {
            const float mid = line(i) + bay * 0.5f;
            const ObjectId x = b.beamsX[s][i][k] = part("Beam", {mid, top - deep * 0.5f, line(k)}, {bay - col, deep, wide}, M::Steel);
            const ObjectId z = b.beamsZ[s][k][i] = part("Beam", {line(k), top - deep * 0.5f, mid}, {wide, deep, bay - col}, M::Steel);
            for (int e = 0; e < 2; ++e) { d.join(x, b.columns[s][i + e][k], grip::Bolted); d.join(z, b.columns[s][k][i + e], grip::Bolted); }
        }
        for (int i = 0; i < 2; ++i) for (int k = 0; k < 2; ++k) {
            const ObjectId f = b.floors[s][i][k] = part("Floor", {line(i) + bay * 0.5f, top + slab * 0.5f, line(k) + bay * 0.5f}, {bay, slab, bay}, M::Concrete);
            for (int e = 0; e < 2; ++e) {
                for (int g = 0; g < 2; ++g) d.join(f, b.columns[s][i + e][k + g], grip::Cast);
                d.join(f, b.beamsX[s][i][k + e], grip::Seat);
                d.join(f, b.beamsZ[s][i + e][k], grip::Seat);
            }
            if (i) d.join(f, b.floors[s][0][k], grip::Seat);
            if (k) d.join(f, b.floors[s][i][0], grip::Seat);
        }
        // Walls stand just inside the outer column lines. Each bay is solid, has a window, or is open.
        enum Kind { Solid, Window, Open };
        const Kind plan[2][4][2] = {{{Window, Open}, {Solid, Window}, {Solid, Window}, {Window, Window}},      // sides: -z, +z, -x, +x
                                    {{Window, Window}, {Window, Solid}, {Window, Solid}, {Window, Window}}};
        for (int side = 0; side < 4; ++side) for (int i = 0; i < 2; ++i) {
            const Kind kind = plan[s][side][i];
            if (kind == Open) continue;
            const bool alongX = side < 2;
            const float out = side % 2 ? 1.0f : -1.0f, room = tall - deep, clear = bay - col;
            const int edge = side % 2 ? 2 : 0;
            auto place = [&](float t, float h) {                               // t along the wall, h above the floor
                const float a = line(i) + bay * 0.5f + t, across = out * (bay - thick * 0.5f);
                return alongX ? glm::vec3(a, y + h, across) : glm::vec3(across, y + h, a);
            };
            auto turned = [&](float w, float h, float t) { return alongX ? glm::vec3(w, h, t) : glm::vec3(t, h, w); };
            const ObjectId left = alongX ? b.columns[s][i][edge] : b.columns[s][edge][i], right = alongX ? b.columns[s][i + 1][edge] : b.columns[s][edge][i + 1];
            const ObjectId over = alongX ? b.beamsX[s][i][edge] : b.beamsZ[s][edge][i];
            const ObjectId under = s == 0 ? ground : alongX ? b.floors[0][i][side % 2] : b.floors[0][side % 2][i];
            const int cols = 4, rows = kind == Solid ? 5 : 2;
            const float w = clear / cols, h = room / 5;
            ObjectId grid[5][4];
            for (int r = 0; r < rows; ++r) for (int k = 0; k < cols; ++k) {
                const ObjectId q = grid[r][k] = part("Brickwork", place((static_cast<float>(k) - 1.5f) * w, (static_cast<float>(r) + 0.5f) * h), turned(w, h, thick), M::Brick);
                b.bricks.push_back(q);
                if (r) d.join(q, grid[r - 1][k], grip::Mortar); else d.join(q, under, grip::Mortar);
                if (k) d.join(q, grid[r][k - 1], grip::Mortar); else d.join(q, left, grip::Tie);
                if (k == cols - 1) d.join(q, right, grip::Tie);
                if (r == 4) d.join(q, over, grip::Tie);
            }
            if (kind != Window) continue;
            ObjectId last = left;
            for (int k = 0; k < 2; ++k) {
                const float gh = room - 2 * h, gw = clear * 0.5f;
                const ObjectId q = part("Window", place((static_cast<float>(k) - 0.5f) * gw, 2 * h + gh * 0.5f), turned(gw, gh, 0.02f), M::Glass);
                b.panes.push_back(q);
                d.join(q, last, grip::Putty);
                for (int e = 0; e < 2; ++e) d.join(q, grid[1][k * 2 + e], grip::Putty);
                d.join(q, over, grip::Putty);
                last = q;
            }
            d.join(last, right, grip::Putty);
        }
    }
    d.settle();
    return b;
}
} // namespace fr
