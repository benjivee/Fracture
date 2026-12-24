#include "game/interiors.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
using M = MaterialId;
constexpr float kDoorWide = 1.1f, kDoorHigh = 2.1f;
float f(int i) { return static_cast<float>(i); }
}

void addSteps(Kit& k, glm::vec3 mid, glm::vec2 size, float rise, float dir, int inside, glm::vec3 paint) {
    const int n = static_cast<int>(std::ceil(rise / 0.33f));                   // the player steps up 0.35 m
    constexpr float landing = 0.72f;                          // room to stand in front of the first step
    const float deep = (size.x - landing) / f(n);
    for (int i = 0; i < n; ++i) {
        const float h = rise * f(i + 1) / f(n);
        ObjectDesc o = Kit::desc("Step", k.place(mid + glm::vec3(dir * (landing + (f(i) + 0.5f) * deep - size.x * 0.5f), h * 0.5f, 0)), {deep, h, size.y}, M::Concrete);
        o.surface = static_cast<int>(Surface::Concrete);
        o.tint = paint * (i % 2 ? 0.92f : 1.0f);
        o.fill = 0.45f / rise;                               // hollow, but as heavy as the floor that is missing above it: columns of unequal load would sink unequally
        o.inside = inside;
        k.add(o);
    }
}

// A floor also lies between the columns, or walls, of one storey and the next. Where stairs take its place a piece of it stays there.
// It is fixed only to what it lies on: joined to the floors around it as well, it would be torn as the columns settle.
void addPad(Kit& k, ObjectId below, glm::vec3 mid, glm::vec3 size) {
    if (below != kNoObject) k.d.join(below, k.d.part(Kit::desc("Floor", k.place(mid), size, M::Concrete), false), grip::Cast);
}

void addStairBay(Kit& k, glm::vec3 mid, float bay, float over, float slab, float keep, float dir, int inside, const Column& a, const Column& b) {
    ObjectDesc o = Kit::desc("Floor", k.place(mid + glm::vec3(0, over + slab * 0.5f, -bay * 0.25f)), {bay, slab, bay * 0.5f}, M::Concrete);
    k.d.joinTouching(k.d.part(o, false), true, &grip::Cleats);
    for (float e : {-1.0f, 1.0f}) {
        const Column& c = e < 0 ? a : b;                     // the pad is as large as what the floor would cover, so that this column gives as much as the others
        addPad(k, c.id, mid + glm::vec3(e * (bay * 0.5f - c.thick * 0.25f), over + slab * 0.5f, bay * 0.5f - c.thick * 0.25f), {c.thick * 0.5f, slab, c.thick * 0.5f});
    }
    const float wide = bay * 0.5f - 0.30f;
    addSteps(k, mid + glm::vec3(0, 0, 0.05f + wide * 0.5f), {bay - 2 * keep - 0.10f, wide}, over + slab, dir, inside);
}

void addRoomWall(Kit& k, bool alongX, glm::vec3 mid, float clear, float room, bool doorLeft, int inside, glm::vec3 paint) {
    // It touches neither columns nor beams, or the weight of the building would find its way into it.
    clear -= 0.10f;
    const float high = room - 0.05f, side = doorLeft ? 1.0f : -1.0f, wide = clear - kDoorWide;
    auto put = [&](float t, float y, float w, float h) {
        ObjectDesc o = Kit::desc("Room wall", k.place(mid + (alongX ? glm::vec3(t, y, 0) : glm::vec3(0, y, t)) + (alongX ? glm::vec3(0, 0, -0.08f) : glm::vec3(-0.08f, 0, 0))), alongX ? glm::vec3(w, h, 0.10f) : glm::vec3(0.10f, h, w), M::Concrete);
        o.surface = static_cast<int>(Surface::Plastic);
        o.tint = paint;
        o.fill = 0.07f;                                      // plasterboard
        o.inside = inside;
        k.add(o);
    };
    put(side * kDoorWide * 0.5f, high * 0.5f, wide, high);
    put(-side * wide * 0.5f, (kDoorHigh + high) * 0.5f, kDoorWide, high - kDoorHigh);
}

void addRooms(Kit& k, int nx, int nz, glm::vec2 corner, float bay, float y, float room, int storey, int inside, const std::function<Span(int, int, bool)>& gap) {
    static const glm::vec3 paints[] = {{0.92f, 0.89f, 0.80f}, {0.62f, 0.78f, 0.82f}, {0.92f, 0.72f, 0.52f}, {0.68f, 0.82f, 0.62f}};
    const glm::vec3 paint = paints[storey % 4];
    for (int j = 1; j < nz; ++j) for (int i = 0; i < nx; ++i) if ((2 * i + j + storey) % 3) { const Span g = gap(i, j, true); addRoomWall(k, true, {g.mid, y, corner.y + f(j) * bay}, g.clear, room, (i + storey) % 2, inside, paint); }
    for (int i = 1; i < nx; ++i) for (int j = 0; j < nz - 1; ++j) if ((i + j + storey) % 2 == 0) { const Span g = gap(i, j, false); addRoomWall(k, false, {corner.x + f(i) * bay, y, g.mid}, g.clear, room, j % 2, inside, paint); }
}

void addLift(Kit& k, glm::vec3 at, bool inside) {
    auto put = [&](const char* name, glm::vec3 p, glm::vec3 size, glm::vec3 paint, float fill, float light) {
        ObjectDesc o = Kit::desc(name, k.place(at + p), size, M::Steel);
        o.surface = static_cast<int>(Surface::PaintedSmooth);
        o.tint = paint;
        o.fill = fill;
        o.light = light;
        o.inside = inside;
        k.add(o);
    };
    put("Lift", {0, 1.25f, 0}, {1.8f, 2.5f, 1.4f}, {0.30f, 0.32f, 0.34f}, 0.015f, 0);
    put("Lift up", {0.76f, 1.42f, -0.71f}, {0.17f, 0.17f, 0.03f}, {0.10f, 0.75f, 0.20f}, 1, 0.12f);
    put("Lift down", {0.76f, 1.14f, -0.71f}, {0.17f, 0.17f, 0.03f}, {0.85f, 0.12f, 0.06f}, 1, 0.12f);
    put("Lift door", {0, 1.10f, -0.72f}, {1.2f, 2.0f, 0.04f}, {0.75f, 0.52f, 0.10f}, 1, 0.05f);
}

static void place(Destruction& d, const std::vector<Furniture>& list, int hidden);
void furnish(Destruction& d, glm::vec3 centre, const std::vector<Furniture>& list) {
    d.site("Furniture", centre, true);
    place(d, list, 0);
}
void furnishTower(Destruction& d, glm::vec3 centre, int tower, const std::vector<Furniture>& list) {
    if (list.empty()) return;
    d.belongs(d.site("Furniture", centre, true), tower);
    place(d, list, 1);
}
static void place(Destruction& d, const std::vector<Furniture>& list, int hidden) {
    Kit k{d, glm::vec3(0)};
    int n = 0;
    for (const Furniture& s : list) {
        auto put = [&](const char* name, glm::vec3 p, glm::vec3 size, M m, float fill, Surface look, glm::vec3 paint) {
            if (s.turned) p = {-p.x, p.y, -p.z};
            ObjectDesc o = Kit::desc(name, s.at + glm::vec3(0, 0.003f, 0) + (s.alongX ? p : glm::vec3(p.z, p.y, p.x)), s.alongX ? size : glm::vec3(size.z, size.y, size.x), m);
            o.surface = static_cast<int>(look);
            o.tint = paint;
            o.fill = fill;
            o.inside = hidden;
            if (s.item == Item::Plant && m == M::Wood) o.shape = ShapeKind::Rock;
            return k.add(o);
        };
        const glm::vec3 cloth[] = {{0.10f, 0.22f, 0.42f}, {0.42f, 0.10f, 0.08f}, {0.12f, 0.32f, 0.20f}, {0.40f, 0.32f, 0.14f}};
        const glm::vec3 c = cloth[n++ % 4], oak(0.80f, 0.66f, 0.50f), pale(0.80f, 0.78f, 0.74f);
        switch (s.item) {
        case Item::Desk:
            for (float e : {-0.62f, 0.62f}) put("Desk", {e, 0.35f, 0}, {0.06f, 0.70f, 0.66f}, M::Wood, 1, Surface::Wood, oak);
            put("Desk", {0, 0.73f, 0}, {1.4f, 0.06f, 0.75f}, M::Wood, 1, Surface::Wood, oak);
            put("Screen", {0.1f, 0.98f, 0.15f}, {0.62f, 0.42f, 0.07f}, M::Plastic, 0.4f, Surface::Plastic, {0.03f, 0.035f, 0.04f});
            break;
        case Item::Table:
            for (float e : {-0.5f, 0.5f}) put("Table", {e, 0.35f, 0}, {0.08f, 0.70f, 0.60f}, M::Wood, 1, Surface::Wood, oak);
            put("Table", {0, 0.73f, 0}, {1.3f, 0.06f, 0.85f}, M::Wood, 1, Surface::Wood, oak);
            break;
        case Item::Bed:
            put("Bed", {0, 0.22f, 0}, {2.0f, 0.44f, 1.0f}, M::Wood, 0.25f, Surface::Fabric, c);
            put("Pillow", {-0.75f, 0.50f, 0}, {0.40f, 0.12f, 0.75f}, M::Wood, 0.06f, Surface::Fabric, pale);
            break;
        case Item::Sofa:
            put("Sofa", {0, 0.21f, 0}, {1.8f, 0.42f, 0.80f}, M::Wood, 0.20f, Surface::Fabric, c);
            put("Sofa", {0, 0.62f, 0.30f}, {1.8f, 0.40f, 0.20f}, M::Wood, 0.20f, Surface::Fabric, c);
            break;
        case Item::Chair:                                    // its back is on the side of -z
            put("Chair", {0, 0.22f, 0}, {0.46f, 0.44f, 0.46f}, M::Wood, 0.20f, Surface::Fabric, c);
            put("Chair", {0, 0.69f, -0.18f}, {0.46f, 0.50f, 0.10f}, M::Wood, 0.40f, Surface::Fabric, c);
            break;
        case Item::Plant:
        {
            const ObjectId pot = put("Plant", {0, 0.25f, 0}, {0.50f, 0.50f, 0.50f}, M::Plastic, 0.5f, Surface::Plastic, pale), leaves = put("Plant", {0, 0.88f, 0}, {0.62f, 0.90f, 0.62f}, M::Wood, 0.05f, Surface::PaintedSmooth, {0.07f, 0.26f, 0.08f});
            d.join(pot, leaves, grip::Nailed, 1.5f);         // they grow out of it
        }
            break;
        case Item::Counter:
            put("Counter", {0, 0.52f, 0}, {2.4f, 1.04f, 0.55f}, M::Wood, 0.25f, Surface::Wood, oak * 0.7f);
            put("Counter", {0, 1.07f, -0.05f}, {2.6f, 0.06f, 0.75f}, M::Stone, 1, Surface::PaintedSmooth, pale);
            break;
        case Item::Cabinet:                                  // drawers of sheet steel, one on the other
            for (int i = 0; i < 2; ++i) put("Cabinet", {0, 0.35f + 0.70f * f(i), 0}, {0.95f, 0.68f + 0.02f * f(i), 0.50f}, M::Steel, 0.02f, Surface::Plastic, i ? glm::vec3(0.42f, 0.50f, 0.55f) : glm::vec3(0.30f, 0.36f, 0.40f));
            break;
        case Item::Shelf:
            put("Shelf", {0, 0.90f, 0}, {1.0f, 1.80f, 0.40f}, M::Wood, 0.35f, Surface::Wood, oak * 0.8f);
            break;
        }
    }
}

void furnishBay(std::vector<Furniture>& out, const Kit& k, glm::vec3 mid, float bay, Room room, int variant) {
    const float r = bay * 0.5f - 1.15f;                      // free of the columns, and of whoever walks along the walls
    const bool flip = variant % 2, large = bay > 7;
    auto put = [&](Item item, float x, float z, bool alongX = true, bool turned = false) {
        if (flip) { std::swap(x, z); alongX = !alongX; }
        out.push_back({item, k.place(mid + glm::vec3(x, 0, z)), alongX, turned});
    };
    auto desk = [&](float x, float z) { put(Item::Desk, x, z); put(Item::Chair, x, z - 0.68f); };
    switch (room) {
    case Room::Office:
        for (float x : {-1.0f, 1.0f}) { desk(x * std::min(r - 0.4f, 1.4f), 1.0f); if (large) desk(x * 1.4f, -1.2f); }
        if (variant % 3 == 0) put(Item::Shelf, 0, r + 0.2f);
        if (variant % 3 == 1) put(Item::Plant, r, -r);
        break;
    case Room::Meeting:
        for (float x : large ? std::vector<float>{-0.67f, 0.67f} : std::vector<float>{0.0f}) {
            put(Item::Table, x, 0);
            for (float e : {-0.32f, 0.32f}) { put(Item::Chair, x + e, -0.80f); put(Item::Chair, x + e, 0.80f, true, true); }
        }
        put(Item::Plant, -r, r);
        break;
    case Room::Lounge:
        put(Item::Sofa, 0, 1.25f);
        put(Item::Sofa, 0, -1.25f, true, true);
        put(Item::Table, 0, 0);
        put(Item::Plant, r, r);
        if (large) put(Item::Shelf, -r, 0, false);
        break;
    case Room::Bedroom:
        put(Item::Bed, -r + 1.0f, -0.9f);
        if (variant % 3) put(Item::Bed, -r + 1.0f, 0.6f);
        put(Item::Shelf, r - 0.4f, r);
        put(Item::Table, r - 0.3f, -0.6f, false);
        put(Item::Chair, r - 1.05f, -0.6f, false);
        break;
    case Room::Archive:
        for (float z : {-1.3f, 0.0f, 1.3f}) for (float x : {-0.52f, 0.52f}) put(z == 0 ? Item::Cabinet : Item::Shelf, x, z);
        break;
    case Room::Lobby:
        put(Item::Sofa, 0, 1.2f);
        put(Item::Plant, r, r);
        put(Item::Plant, -r, r);
        break;
    }
}

void officeFloor(std::vector<Furniture>& out, const Kit& k, int nx, int nz, glm::vec2 corner, float bay, float y, int storey, Item main) {
    for (int i = 0; i < nx; ++i) for (int j = 0; j < nz; ++j) {
        if ((i + j + storey) % 2 || (j == nz - 1 && i < 2)) continue;           // the stairs are there
        const glm::vec3 mid(corner.x + (f(i) + 0.5f) * bay, y, corner.y + (f(j) + 0.5f) * bay);
        if (storey == 0 && j == 0 && i == nx / 2) continue;                     // behind the front door
        out.push_back({main, k.place(mid + glm::vec3(0.2f, 0, 0.3f)), (i + storey) % 3 != 0});
        if ((i + 2 * j + storey) % 3 == 0) out.push_back({Item::Shelf, k.place(mid + glm::vec3(-bay * 0.5f + 0.95f, 0, -bay * 0.5f + 0.75f)), true});
    }
}
} // namespace fr
