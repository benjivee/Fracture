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

float canyon(float x, float z) {
    // How wide the bottom is: the lake, the narrows with the dam, and the plain with the town.
    float half = z < kDam ? glm::mix(24.0f, 58.0f, smooth(kDam - 8, kDam - 40, z)) : glm::mix(24.0f, 34.0f, smooth(kDam + 12, kMouth - 20, z));
    if (z > kMouth - 24) half = glm::mix(half, 150.0f, smooth(kMouth - 24, kMouth + 26, z));
    const float bend = z < kDam - 20 || (z > kDam + 12 && z < kMouth) ? (noise(z * 0.05f, x > kRiver ? 3.0f : 7.0f) - 0.5f) * 12 : 0;
    float d = std::abs(x - kRiver) - half + bend;
    d = std::max(d, z < kDam - 60 ? kCanyonLo.y + 16 - z : -1.0f);                             // the far end of the lake
    bool low = std::abs(x - kRiver) <= 15;                   // a low bank at the southern edge, with ways through it for the river and for floods
    for (float a : kArches) low |= std::abs(x - a) < kArchHalf + 1;
    if (!low) d = std::max(d, (z - (kCanyonHi.y - 7)) * 0.42f);
    d = std::max(d, (kCanyonLo.x + 20 - x) * 1.2f);          // red rocks along the western edge
    // Steps of rock, each with a steep face.
    float h = 0;
    if (d > 0) {
        const float t = d / (std::abs(z - kDam) < 13 ? 4.0f : 13.0f), level = std::floor(t);             // upright cliffs at the dam
        h = 9 * (level + smooth(0, 0.42f, t - level)) + (noise(x * 0.07f, z * 0.07f) - 0.5f) * 5 * std::min(1.0f, t);
        h = std::min(h, 34 + 6 * noise(x * 0.03f, z * 0.03f));
        if (z > kMouth + 26) h = std::min(h, x < kRiver ? 16.0f : 5.0f);
    } else if (z < kDam - 16) h = 0.045f * (kDam - 16 - z);  // the bottom of the lake
    // Rocks close the lake in the north. They stand well above the water, or it would end in mid-air at the edge of the canyon.
    if (z < kCanyonLo.y + 34) h = std::max(h, (kLake + 6 + 6 * noise(x * 0.06f, 3)) * smooth(kCanyonLo.y + 34 - 8 * noise(x * 0.05f, 6), kCanyonLo.y + 6, z));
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
    // In the north they end at the desert and at the woods below Fire Mountain. Only the red rocks go on.
    h *= std::max(smooth(kSteppeLo.y, kSteppeLo.y + 44, z), smooth(kSteppeLo.x + 34, kSteppeLo.x, x));
    return std::max(0.0f, h * side);
}

// Dunes, a beach and the bottom of the sea.
float coast(float x, float z) {
    const float dune = (1.2f + 4.2f * noise(x * 0.045f + 5, z * 0.07f)) * smooth(120, 133, z) * smooth(153, 138, z) * smooth(-84, -72, x) * smooth(96, 86, x);
    const float shore = -9.0f * smooth(140, 250, z) - 1.2f * smooth(142, 158, z);
    const float head = 13 * smooth(-58, -82, x) * smooth(146, 168, z) * (0.6f + 0.8f * noise(x * 0.11f, z * 0.11f));       // rocks in the west
    return std::max(-9.0f, shore + dune + head);
}

// A cone with a crater. The rim is lower in the east, and from there a gully runs down to the plain with the village.
float volcano(float x, float z) {
    const glm::vec2 d = glm::vec2(x, z) - kCrater;
    const float r = glm::length(d), a = std::atan2(d.y, d.x), out = std::clamp((r - kRim) / (kFoot - kRim), 0.0f, 1.0f);
    const float ribs = 0.5f + 0.5f * std::sin(a * 9 + 3 * noise(a * 2 + 9, r * 0.02f)), breach = std::exp(-a * a / 0.09f);
    float h = kTop * std::pow(1 - out, 1.45f) - 5.5f * ribs * out * (1 - out) * 2.2f + 3 * (noise(x * 0.08f, z * 0.08f) - 0.5f) * smooth(1, 0.8f, out);
    h -= 9 * breach * smooth(kFoot, kRim + 6, r);
    h -= 3.5f * std::exp(-d.y * d.y / 90) * smooth(0, 24, d.x) * smooth(kFoot + 14, kFoot - 30, r);          // the gully
    if (r < kRim) h = glm::mix(kPit, h, smooth(kCraterFloor, kRim, r));
    h = std::max(h, 0.0f);
    if (r >= kFoot) h = 0;
    // Banks of old lava on both sides of the gully lead whatever comes down it to the village.
    const float off = (std::abs(z - kCrater.y) - 31 - 3 * noise(x * 0.05f, z > kCrater.y ? 7.0f : 2.0f)) / 8;
    h += 5.0f * std::max(0.0f, 1 - off * off) * smooth(kCrater.x + 74, kCrater.x + 100, x) * smooth(kCrater.x + 182, kCrater.x + 164, x);
    // Hills close the west, the north and the east. In the south its foot runs out into the woods of the valley.
    const float roll = 6 * noise(x * 0.03f + 11, z * 0.03f) + 2.5f * noise(x * 0.08f, z * 0.08f + 4);
    h = std::max(h, (9 + roll) * smooth(36, 54, x) * smooth(80, 58, x));
    h = std::max(h, (7 + roll) * smooth(-478, -496, z));
    h = std::max(h, (6 + roll) * smooth(448, 474, x));
    return std::max(0.0f, h * smooth(36, 48, x) * smooth(kVolcanoHi.y, kVolcanoHi.y - 40, z));
}

// The table mountain above the halls of the Military Base: a cliff in the north and the east, a ledge, and an uneven top.
float table(float x, float z) {
    const float gates = smooth(-240, -230, x);               // straight and as high everywhere in front of the halls, rugged beside them
    const float in = std::min(z - kRocksLo.y - glm::mix(26 * noise(x * 0.055f, 9), 0.0f, gates), kRocksHi.x - x + 5 * (noise(z * 0.07f, 4) - 0.5f) * smooth(kRocksLo.y + 12, kRocksLo.y + 24, z));
    return 15.5f * smooth(0, 6, in) + (7 + 5 * noise(x * 0.05f, z * 0.05f)) * smooth(10, 24, in) + 5 * (noise(x * 0.10f, z * 0.10f) - 0.5f) * smooth(8, 16, in);
}

// The canyon's northern rocks go down to the desert in two steps. In front of the gate a ridge hides the base from the Dust Hills; the road
// goes through a cleft in it.
float mesa(float x, float z) {
    const float top = x < kCanyonHi.x ? canyon(x, kCanyonLo.y) : steppe(x, kSteppeLo.y);
    const float in = (z - kMesaLo.y) / (kMesaHi.y - kMesaLo.y) + 0.5f * (noise(x * 0.06f, 5) - 0.5f) * smooth(kMesaHi.y, kMesaHi.y - 10, z) * smooth(kMesaLo.y, kMesaLo.y + 8, z);
    float h = top * (0.45f * smooth(0.05f, 0.35f, in) + 0.55f * smooth(0.60f, 0.98f, in));
    if (x < kRocksHi.x + 12) h = std::max(h, table(x, z) * smooth(kMesaHi.y, kMesaHi.y - 12, z));
    if (x > kCanyonHi.x + 6 && (x < -27 || x > -9)) h = std::max(h, (9 + 6 * noise(x * 0.09f, 12)) * smooth(kMesaHi.y, kMesaHi.y - 9, z) * smooth(kMesaLo.y, kMesaLo.y + 9, z) * smooth(kMesaHi.x + 1, kMesaHi.x - 8, x));
    return h;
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
// Without the squares in front of the halls.
Grid hollow(Grid g) {
    for (float x : kHalls) for (int i = 0; i + 1 < g.w; ++i) if (std::abs(g.lo.x + g.step * (static_cast<float>(i) + 0.5f) - x) < kGateHalf) g.skip[static_cast<size_t>(i)] = 1;
    return g;
}
}

bool cave(glm::vec3 p) {
    if (p.x < kHalls[0] - 16 || p.x > kHalls[2] + 16 || p.z < kRocksLo.y - 1 || p.z > kBunkerBack + 2) return false;
    if (p.z < kHallBack + 2 && p.y < kHallHigh + 1) for (float x : kHalls) if (std::abs(p.x - x) < kHallHalf + 2) return true;
    const float x = std::abs(p.x - kHalls[1]);
    return (x < kTunnelHalf + 1.5f && p.z > kHallBack - 1 && p.z < kTunnelEnd + 1 && p.y < 6) || (x < kBunkerHalf + 1.5f && p.z > kTunnelEnd - 1.5f && p.y < 1);
}

float Grid::height(glm::vec2 p) const {
    const glm::vec2 q = (p - lo) / step;
    const int i = std::clamp(static_cast<int>(q.x), 0, w - 2), j = std::clamp(static_cast<int>(q.y), 0, h - 2);
    const float u = std::clamp(q.x - static_cast<float>(i), 0.0f, 1.0f), v = std::clamp(q.y - static_cast<float>(j), 0.0f, 1.0f);
    const float a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
    return u + v < 1 ? a + (b - a) * u + (c - a) * v : d + (c - d) * (1 - u) + (b - d) * (1 - v);
}

std::vector<glm::vec3> Grid::triangles(const std::vector<uint8_t>& without) const {
    std::vector<glm::vec3> out;
    auto point = [&](int i, int j) { return glm::vec3(lo.x + step * static_cast<float>(i), at(i, j), lo.y + step * static_cast<float>(j)); };
    for (int j = 0; j + 1 < h; ++j) for (int i = 0; i + 1 < w; ++i) {
        if (!without.empty() && without[static_cast<size_t>(j * (w - 1) + i)]) continue;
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

const Grid& grid(int which) {
    static const Grid all[] = {make(kCanyonLo, kCanyonHi, canyon), make(kSteppeLo, kSteppeHi, steppe), make(kCoastLo, kCoastHi, coast), make(kVolcanoLo, kVolcanoHi, volcano), make(kMesaLo, kMesaHi, mesa), hollow(make(kRocksLo, kRocksHi, table))};
    return all[which];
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
                const bool rock = (k == Canyon || k == Mesa || k == Rocks) && (m.y > 0.6f || (m.y < -0.2f && n.y < 0.97f));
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
