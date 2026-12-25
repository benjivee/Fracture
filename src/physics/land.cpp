#include "physics/land.h"
#include <algorithm>
#include <cmath>

namespace fr::land {
namespace {
float smooth(float a, float b, float x) { const float t = std::clamp((x - a) / (b - a), 0.0f, 1.0f); return t * t * (3 - 2 * t); }
float hash(int x, int z) { uint32_t n = static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(z) * 668265263u; n = (n ^ (n >> 13)) * 1274126177u; return static_cast<float>((n ^ (n >> 16)) & 0xffff) / 65535.0f; }
float noise(float x, float z) {
    const int i = static_cast<int>(std::floor(x)), j = static_cast<int>(std::floor(z));
    float u = x - std::floor(x), v = z - std::floor(z);
    u = u * u * (3 - 2 * u);
    v = v * v * (3 - 2 * v);
    return glm::mix(glm::mix(hash(i, j), hash(i + 1, j), u), glm::mix(hash(i, j + 1), hash(i + 1, j + 1), u), v);
}

float peak(float x, float z) {
    // Two rows of lower tops beside the main one, cut off towards the edges of the region.
    const float sides = smooth(kPeakLo.y, kPeakLo.y + 58, z) * smooth(kPeakHi.y, kPeakHi.y - 58, z);
    const float up = std::pow(std::clamp((x - kFoot) / (kRidge - kFoot), 0.0f, 1.0f), 1.18f), down = smooth(kPeakHi.x - 2, kRidge, x);
    const float off = std::abs(z - kGully) / 46;
    float h = 104 * std::min(up, x > kRidge ? down : 1.0f) * (0.25f + 0.75f * sides) * sides;
    h += 15 * std::min(1.0f, up * 3) * std::min(1.0f, off * off) * sides * down;              // the hollow
    h += (noise(x * 0.045f, z * 0.045f) - 0.5f) * 16 * up * sides * down * std::min(1.0f, 0.25f + off);
    h += (noise(x * 0.16f + 9, z * 0.16f) - 0.5f) * 4 * up * sides * down * std::min(1.0f, 0.2f + off);
    return x < kFoot + 1 ? 0 : std::max(0.0f, h);
}

float canyon(float x, float z) {
    // How wide the bottom is: the lake, the narrows with the dam, and the plain with the town.
    float half = z < kDam ? glm::mix(24.0f, 58.0f, smooth(kDam - 8, kDam - 40, z)) : glm::mix(24.0f, 34.0f, smooth(kDam + 12, kMouth - 20, z));
    if (z > kMouth - 24) half = glm::mix(half, 150.0f, smooth(kMouth - 24, kMouth + 26, z));
    const float bend = z < kDam - 20 || (z > kDam + 12 && z < kMouth) ? (noise(z * 0.05f, x > kRiver ? 3.0f : 7.0f) - 0.5f) * 12 : 0;
    float d = std::abs(x - kRiver) - half + bend;
    d = std::max(d, z < kDam - 60 ? kCanyonLo.y + 16 - z : -1.0f);                             // the far end of the lake
    if (std::abs(x - kRiver) > 15) d = std::max(d, (z - (kCanyonHi.y - 7)) * 0.42f);       // a low bank at the southern edge
    d = std::max(d, (kCanyonLo.x + 20 - x) * 1.2f);          // red rocks along the western edge
    // Steps of rock, each with a steep face.
    float h = 0;
    if (d > 0) {
        const float t = d / (std::abs(z - kDam) < 13 ? 4.0f : 13.0f), level = std::floor(t);             // upright cliffs at the dam
        h = 9 * (level + smooth(0, 0.42f, t - level)) + (noise(x * 0.07f, z * 0.07f) - 0.5f) * 5 * std::min(1.0f, t);
        h = std::min(h, 34 + 6 * noise(x * 0.03f, z * 0.03f));
        if (z > kMouth + 26) h = std::min(h, x < kRiver ? 16.0f : 5.0f);
    } else if (z < kDam - 16) h = 0.045f * (kDam - 16 - z);  // the bottom of the lake
    if (d < 0 && z > kDam + 14) h = std::min(h, -2.6f * smooth(12.5f, 6.5f, std::abs(x - kRiver)) * smooth(kDam + 14, kDam + 34, z));      // the river bed
    if (x > kRiver && z > kMouth - 10) h *= std::max(smooth(kMouth + 12, kMouth - 10, z), smooth(kCanyonHi.x - 4, kCanyonHi.x - 26, x));       // the way out to the east is open
    if (x > kCanyonHi.x - 4 && z > kMouth + 12) h = std::min(h, 0.0f);
    return std::max(h, -2.6f);
}

// Dry hills. In the west they lean on the rocks of the canyon, in the east they run out into the meadows.
float steppe(float x, float z) {
    const float roll = 11 * noise(x * 0.021f + 3, z * 0.021f) + 4.5f * noise(x * 0.055f, z * 0.055f + 8) + 1.2f * noise(x * 0.15f, z * 0.15f);
    const float edge = canyon(kCanyonHi.x, z), side = smooth(96, 52, x);
    float h = glm::mix(edge, roll * smooth(kSteppeHi.y, kSteppeHi.y - 34, z), smooth(kSteppeLo.x, kSteppeLo.x + 62, x));
    h += 24 * smooth(-236, -288, z) * smooth(96, 40, x);     // high ground closes the north
    return std::max(0.0f, h * side);
}

// Dunes, a beach and the bottom of the sea.
float coast(float x, float z) {
    const float dune = (1.2f + 4.2f * noise(x * 0.045f + 5, z * 0.07f)) * smooth(120, 133, z) * smooth(153, 138, z) * smooth(-84, -72, x) * smooth(96, 86, x);
    const float shore = -9.0f * smooth(140, 250, z) - 1.2f * smooth(142, 158, z);
    const float head = 13 * smooth(-58, -82, x) * smooth(146, 168, z) * (0.6f + 0.8f * noise(x * 0.11f, z * 0.11f));       // rocks in the west
    return std::max(-9.0f, shore + dune + head);
}

// Rough meadows that climb towards the mountain, and a rocky edge above the sea.
float foot(float x, float z) {
    const float wide = smooth(kFootLo.x, kFootLo.x + 26, x) * smooth(kFootHi.x, kFootHi.x - 26, x);
    return (7.5f * noise(x * 0.035f, z * 0.05f + 2) * smooth(94, 118, z) + 6 * smooth(130, 152, z) * noise(x * 0.12f, 4)) * wide;
}

Grid make(glm::vec2 lo, glm::vec2 hi, float (*f)(float, float)) {
    Grid g;
    g.lo = lo;
    g.step = 6;
    g.w = static_cast<int>((hi.x - lo.x) / g.step + 0.5f) + 1;
    g.h = static_cast<int>((hi.y - lo.y) / g.step + 0.5f) + 1;
    for (int j = 0; j < g.h; ++j) for (int i = 0; i < g.w; ++i) g.y.push_back(f(lo.x + g.step * static_cast<float>(i), lo.y + g.step * static_cast<float>(j)));
    // Where it is flat at height 0 there are ordinary slabs of ground.
    for (int j = 0; j + 1 < g.h; ++j) for (int i = 0; i + 1 < g.w; ++i) g.skip.push_back(g.at(i, j) == 0 && g.at(i + 1, j) == 0 && g.at(i, j + 1) == 0 && g.at(i + 1, j + 1) == 0);
    return g;
}
}

float Grid::height(glm::vec2 p) const {
    const glm::vec2 q = (p - lo) / step;
    const int i = std::clamp(static_cast<int>(q.x), 0, w - 2), j = std::clamp(static_cast<int>(q.y), 0, h - 2);
    const float u = std::clamp(q.x - static_cast<float>(i), 0.0f, 1.0f), v = std::clamp(q.y - static_cast<float>(j), 0.0f, 1.0f);
    const float a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
    return u + v < 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v);
}

std::vector<glm::vec3> Grid::triangles() const {
    std::vector<glm::vec3> out;
    auto point = [&](int i, int j) { return glm::vec3(lo.x + step * static_cast<float>(i), at(i, j), lo.y + step * static_cast<float>(j)); };
    for (int j = 0; j + 1 < h; ++j) for (int i = 0; i + 1 < w; ++i) {
        if (!skip.empty() && skip[static_cast<size_t>(j * (w - 1) + i)]) continue;
        const glm::vec3 a = point(i, j), b = point(i + 1, j), c = point(i, j + 1), d = point(i + 1, j + 1);
        for (glm::vec3 p : {a, c, b, b, c, d}) out.push_back(p);
    }
    // The sides, where hills are cut off at the edge.
    auto side = [&](int i0, int j0, int i1, int j1) {
        const glm::vec3 a = point(i0, j0), b = point(i1, j1), c(a.x, std::min(a.y, -4.0f), a.z), d(b.x, std::min(b.y, -4.0f), b.z);
        if (a.y > 0.1f || b.y > 0.1f) for (glm::vec3 p : {a, b, c, b, d, c}) out.push_back(p);
    };
    if (!skip.empty()) {
        for (int i = 0; i + 1 < w; ++i) { side(i, 0, i + 1, 0); side(i + 1, h - 1, i, h - 1); }
        for (int j = 0; j + 1 < h; ++j) { side(0, j + 1, 0, j); side(w - 1, j, w - 1, j + 1); }
    }
    return out;
}

Grid& drift() { static Grid g; return g; }
const Grid& grid(int which) {
    static const Grid all[] = {make(kPeakLo, kPeakHi, peak), make(kCanyonLo, kCanyonHi, canyon), {}, make(kSteppeLo, kSteppeHi, steppe), make(kCoastLo, kCoastHi, coast), make(kFootLo, kFootHi, foot)};
    return which == Drift ? drift() : all[which];
}
float height(glm::vec2 p) {
    for (int k : kHills) if (grid(k).inside(p)) return grid(k).height(p);
    return 0;
}
glm::vec3 normal(glm::vec2 p) {
    constexpr float e = 0.6f;
    return glm::normalize(glm::vec3(height(p - glm::vec2(e, 0)) - height(p + glm::vec2(e, 0)), 2 * e, height(p - glm::vec2(0, e)) - height(p + glm::vec2(0, e))));
}

const std::vector<Piece>& pieces() {
    static const std::vector<Piece> all = [] {
        std::vector<Piece> out;
        for (int k : kHills) {
            const Grid& g = grid(k);
            const auto t = g.triangles();
            constexpr float kWide = 60;
            const int nx = static_cast<int>(std::ceil(static_cast<float>(g.w) * g.step / kWide)), nz = static_cast<int>(std::ceil(static_cast<float>(g.h) * g.step / kWide));
            std::vector<Piece> grid2(static_cast<size_t>(nx * nz * 2));
            for (size_t i = 0; i < t.size(); i += 3) {
                const glm::vec3 m = (t[i] + t[i + 1] + t[i + 2]) / 3.0f, n = glm::normalize(glm::cross(t[i + 1] - t[i], t[i + 2] - t[i]));
                const bool rock = k == Peak ? n.y < 0.66f : k != Canyon ? false : m.y > 0.6f || (m.y < -0.2f && n.y < 0.97f);
                const int x = static_cast<int>((m.x - g.lo.x) / kWide), z = static_cast<int>((m.z - g.lo.y) / kWide);
                Piece& p = grid2[static_cast<size_t>((z * nx + x) * 2 + rock)];
                p.which = k;
                p.rock = rock;
                for (size_t q = 0; q < 3; ++q) p.corners.push_back(t[i + q]);
            }
            for (Piece& p : grid2) if (!p.corners.empty()) {
                glm::vec3 lo(1e9f), hi(-1e9f);
                for (glm::vec3 c : p.corners) { lo = glm::min(lo, c); hi = glm::max(hi, c); }
                p.pos = glm::round((lo + hi) * 0.25f) * 2.0f;                      // whole tiles of the texture, so that the pieces fit together
                p.size = glm::max(glm::max(hi - p.pos, p.pos - lo) * 2.0f, glm::vec3(1));
                for (glm::vec3& c : p.corners) c = (c - p.pos) / p.size;
                out.push_back(std::move(p));
            }
        }
        return out;
    }();
    return all;
}

std::vector<glm::vec4> flats(int which) {
    const Grid& g = grid(which);
    std::vector<uint8_t> left = g.skip;
    const int w = g.w - 1, h = g.h - 1;
    auto is = [&](int i, int j) -> uint8_t& { return left[static_cast<size_t>(j * w + i)]; };
    std::vector<glm::vec4> out;
    for (int j = 0; j < h; ++j) for (int i = 0; i < w; ++i) if (is(i, j)) {
        int e = i, d = j + 1;
        while (e < w && is(e, j)) ++e;
        for (bool same = true; d < h && same; d += same) for (int x = i; x < e; ++x) same &= is(x, d) != 0;
        for (int z = j; z < d; ++z) for (int x = i; x < e; ++x) is(x, z) = 0;
        out.push_back({g.lo.x + g.step * static_cast<float>(i), g.lo.y + g.step * static_cast<float>(j), g.lo.x + g.step * static_cast<float>(e), g.lo.y + g.step * static_cast<float>(d)});
    }
    return out;
}
} // namespace fr::land
