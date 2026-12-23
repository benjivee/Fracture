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
const Material& material(MaterialId id) { return kMaterials[static_cast<int>(id)]; }
} // namespace fr
