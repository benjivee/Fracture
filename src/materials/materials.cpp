#include "materials/materials.h"

namespace fr {
// Densities are typical real-world values. Friction and restitution are starting values for play.
static const Material kMaterials[kMaterialCount] = {
    {"Concrete", 2400.0f, 0.70f, 0.05f, 0.0f, 0.012f, {1.00f, 1.00f, 1.00f}},
    {"Steel",    7850.0f, 0.45f, 0.18f, 1.0f, 0.006f, {1.00f, 1.00f, 1.00f}},
    {"Wood",      500.0f, 0.55f, 0.22f, 0.0f, 0.008f, {1.00f, 1.00f, 1.00f}},
    {"Brick",    1900.0f, 0.75f, 0.05f, 0.0f, 0.008f, {1.00f, 1.00f, 1.00f}},
    {"Glass",    2500.0f, 0.30f, 0.12f, 0.0f, 0.003f, {0.85f, 0.95f, 0.92f}},
    {"Stone",    2600.0f, 0.70f, 0.08f, 0.0f, 0.020f, {1.00f, 1.00f, 1.00f}},
    {"Plastic",  1100.0f, 0.35f, 0.35f, 0.0f, 0.015f, {0.12f, 0.33f, 0.75f}},
    {"Rubber",   1200.0f, 0.95f, 0.78f, 0.0f, 0.015f, {1.00f, 1.00f, 1.00f}},
};
// Stiffness and strength are typical handbook values. Concrete counts as reinforced, so it takes some
// tension. Toughness and parting energy are tuned for play: real walls take longer to knock down by hand.
static const Strength kStrengths[kMaterialCount] = {
    //                       GPa    MPa: pull  push   cut    bend   J/m3      J/m2
    {Breaks::Chunks,         30.0f,      3.5f, 35.0f, 4.0f,  12.0f, 80000.0f, 12000.0f},
    {Breaks::Bends,         200.0f,    250.0f, 250.f, 145.f, 250.f, 9.0e5f,   60000.0f},
    {Breaks::Splinters,      11.0f,     30.0f, 25.0f, 5.0f,  40.0f, 26000.0f, 9000.0f},
    {Breaks::Bricks,          8.0f,      0.5f, 10.0f, 0.7f,  1.0f,  15000.0f, 1500.0f},
    {Breaks::Shards,         70.0f,     30.0f, 200.f, 20.0f, 40.0f, 2500.0f,  300.0f},
    {Breaks::Chunks,         45.0f,      6.0f, 90.0f, 10.0f, 10.0f, 1.1e5f,   10000.0f},
    {Breaks::Cracks,          2.4f,     40.0f, 60.0f, 30.0f, 60.0f, 60000.0f, 20000.0f},
    {Breaks::Squashes,        0.01f,    15.0f, 15.0f, 8.0f,  15.0f, 1.0e9f,   1.0e6f},
};
const Strength& strength(MaterialId id) { return kStrengths[static_cast<int>(id)]; }
const Material& material(MaterialId id) { return kMaterials[static_cast<int>(id)]; }
} // namespace fr
