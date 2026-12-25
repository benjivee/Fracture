#include "physics/climate.h"
#include "physics/land.h"
#include <algorithm>

namespace fr::climate {
namespace {
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float away(glm::vec2 p, glm::vec2 a, glm::vec2 b) {
    const glm::vec2 d = b - a;
    return glm::distance(p, a + d * std::clamp(glm::dot(p - a, d) / glm::dot(d, d), 0.0f, 1.0f));
}
}

const std::vector<Track>& tracks() {
    static const std::vector<Track> all{
        {{{98, -151}, {62, -146}, {30, -132}, {2, -128}, {-26, -112}, {-52, -92}, {-88, -78}, {-120, -66}, {-148, -56}}},       // Red Canyon to Green Valley
        {{{-148, 122}, {-118, 121}, {-84, 112}, {-48, 124}, {-12, 130}, {30, 126}, {62, 124}, {84, 108}, {98, 102}}},           // Red Canyon to Harbor Bay
        {{{340, 102}, {364, 106}, {392, 118}, {424, 114}, {456, 106}, {486, 116}, {520, 126}}}};                                // Harbor Bay to Frost Peak
    return all;
}

Place at(glm::vec2 p) {
    Place c;
    const float x = p.x, z = p.y;
    // Snow comes down from the mountain to the last houses of the city, and into the military base.
    c.snow = smooth(388, 486, x) * smooth(-152, -84, z);
    // Sand blows out of the canyon into the industrial district and up into the hills, and there is a beach.
    const float hills = smooth(-80, -110, z);
    c.sand = glm::mix(smooth(44, -80, x), smooth(24, -86, x), hills);
    c.sand = std::max(c.sand, smooth(124, 142, z) * smooth(150, 97, x));
    // Meadows in the valley and around the base, thinner towards the city, dry in the hills, rough grass below the mountain.
    if (x > 96) {
        c.grass = smooth(-34, -84, z);
        if (x > 342) c.grass = std::max(c.grass, std::max(smooth(90, 104, z) * smooth(342, 352, x), smooth(412, 456, x)));
    } else {
        c.grass = std::max(smooth(-70, 60, x) * smooth(-62, -100, z), 0.42f * smooth(-84, 30, x) * std::max(smooth(-34, -50, z), smooth(76, 92, z)) * smooth(150, 134, z));
    }
    for (const Track& t : tracks()) for (size_t i = 0; i + 1 < t.points.size(); ++i) c.path = std::max(c.path, smooth(4.6f, 1.2f, away(p, t.points[i], t.points[i + 1])));
    return c;
}

float dust(glm::vec3 p) { return smooth(20, -130, p.x) * smooth(170, 60, p.y); }
float cold(glm::vec3 p) { return smooth(420, 500, p.x) * smooth(-160, -90, p.z); }

std::vector<uint8_t> picture() {
    std::vector<uint8_t> out;
    out.reserve(static_cast<size_t>(kPoints.x * kPoints.y) * 4);
    for (int j = 0; j < kPoints.y; ++j) for (int i = 0; i < kPoints.x; ++i) {
        const Place c = at(kLo + kSize * (glm::vec2(i, j) + 0.5f) / glm::vec2(kPoints));
        for (float v : {c.sand, c.snow, c.grass, c.path}) out.push_back(static_cast<uint8_t>(v * 255 + 0.5f));
    }
    return out;
}
} // namespace fr::climate
