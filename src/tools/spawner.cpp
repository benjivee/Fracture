#include "tools/spawner.h"
#include <algorithm>

namespace fr {
static const SpawnItem kItems[] = {
    {"Block",  ShapeKind::Box,      {0.60f, 0.60f, 0.60f}, 1.00f, 1.0f},
    {"Crate",  ShapeKind::Box,      {0.80f, 0.80f, 0.80f}, 0.12f, 1.0f},
    {"Beam",   ShapeKind::Box,      {0.20f, 0.20f, 2.40f}, 0.35f, 1.0f},
    {"Plank",  ShapeKind::Box,      {0.22f, 0.05f, 2.20f}, 1.00f, 1.0f},
    {"Slab",   ShapeKind::Box,      {1.50f, 0.12f, 1.50f}, 1.00f, 1.0f},
    {"Brick",  ShapeKind::Box,      {0.22f, 0.07f, 0.11f}, 1.00f, 1.0f},
    {"Column", ShapeKind::Cylinder, {0.36f, 1.80f, 0.36f}, 1.00f, 1.0f},
    {"Barrel", ShapeKind::Barrel,   {0.60f, 0.90f, 0.60f}, 0.08f, 1.0f},
    {"Ball",   ShapeKind::Sphere,   {0.50f, 0.50f, 0.50f}, 0.25f, 1.0f},
    {"Rock",   ShapeKind::Rock,     {0.80f, 0.70f, 0.80f}, 1.00f, 1.0f},
};
std::span<const SpawnItem> spawnCatalogue() { return kItems; }

std::string objectName(const ObjectDesc& d) {
    const std::string mat = material(d.mat).name;
    if (std::string(d.name).starts_with(mat) || std::string(d.name).find(' ') != std::string::npos) return d.name;
    return mat + " " + d.name;
}

ObjectDesc describe(int item, MaterialId mat, float scale) {
    const SpawnItem& it = kItems[item];
    ObjectDesc d;
    d.name = it.name;
    d.shape = it.shape;
    d.size = it.size * scale;
    d.fill = it.fill;
    d.mat = mat;
    d.tint = material(mat).tint;
    d.uvScale = it.uvScale;
    return d;
}

ObjectId spawnAt(Physics& p, int item, MaterialId mat, float scale, glm::vec3 eye, glm::vec3 dir, float yaw) {
    ObjectDesc d = describe(item, mat, scale);
    const float around = glm::length(d.size) * 0.5f;
    float dist = 3.2f;                                                 // close enough to pick up
    if (auto hit = p.raycast(eye, dir, 12.0f)) dist = hit->distance < 3.2f || dir.y < -0.12f ? hit->distance : dist;
    dist = std::max(dist - around * 0.6f, around + 0.7f);
    d.at.pos = eye + dir * dist;
    // Lift it clear of the ground so that it lands instead of starting inside it.
    if (auto floor = p.raycast(d.at.pos + glm::vec3(0, around + 0.2f, 0), {0, -1, 0}, around * 2 + 0.4f))
        d.at.pos.y = std::max(d.at.pos.y, floor->point.y + d.size.y * 0.5f + 0.06f);
    d.at.rot = glm::angleAxis(yaw, glm::vec3(0, 1, 0));
    return p.add(d, true);
}
} // namespace fr
