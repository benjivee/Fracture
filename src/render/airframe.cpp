#include "render/airframe.h"
#include "render/cells.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <string_view>

namespace fr {
namespace {
constexpr float kPi = 3.14159265f, kHalf = kPi * 0.5f;
float f(int i) { return static_cast<float>(i); }
float power(float v, float e) { return std::copysign(std::pow(std::abs(v), e), v); }

struct Skin {
    AirMesh& m;
    glm::vec3 at, size;                                      // the box of the piece
    using Points = std::function<glm::vec3(int, int)>;
    void put(glm::vec3 p, glm::vec3 n) { m.v.push_back({(p - at) / size, glm::normalize(n) * size}); }      // the shader divides by the size again
    // A sheet of rows and columns, seen from the side away from `core`. Normals come from the neighbours; `closed` joins the last column to the first.
    void sheet(int rows, int cols, const Points& point, const std::function<glm::vec3(glm::vec3)>& core, bool closed = false) {
        std::vector<glm::vec3> p, n;
        for (int j = 0; j < rows; ++j) for (int i = 0; i < cols; ++i) p.push_back(point(j, i));
        auto P = [&](int j, int i) {
            if (closed) i = (i + (cols - 1) * 4) % (cols - 1);
            return p[static_cast<size_t>(std::clamp(j, 0, rows - 1) * cols + std::clamp(i, 0, cols - 1))];
        };
        float vote = 0;
        for (int j = 0; j < rows; ++j) for (int i = 0; i < cols; ++i) {
            const glm::vec3 c = P(j, i);
            glm::vec3 sum(0);
            for (int a : {-1, 1}) for (int b : {-1, 1}) {
                glm::vec3 u(0), w(0);
                for (int k = 1; k < 4 && glm::dot(u, u) < 1e-9f; ++k) u = (P(j, i + a * k) - c) * f(a);
                for (int k = 1; k < 4 && glm::dot(w, w) < 1e-9f; ++k) w = (P(j + b * k, i) - c) * f(b);
                if (glm::dot(u, u) < 1e-9f && glm::dot(w, w) > 1e-9f) u = (P(j + b, i + 1) - P(j + b, i - 1));       // at a tip
                const glm::vec3 x = glm::cross(u, w);
                if (glm::dot(x, x) > 1e-14f) sum += glm::normalize(x);
            }
            if (glm::dot(sum, sum) < 1e-9f) sum = c - core(c);
            if (glm::dot(sum, sum) < 1e-9f) sum = {0, 1, 0};
            n.push_back(glm::normalize(sum));
            vote += glm::dot(n.back(), c - core(c));
        }
        const uint32_t base = static_cast<uint32_t>(m.v.size());
        for (size_t k = 0; k < p.size(); ++k) put(p[k], vote < 0 ? -n[k] : n[k]);
        for (int j = 0; j + 1 < rows; ++j) for (int i = 0; i + 1 < cols; ++i) {
            const uint32_t a = base + static_cast<uint32_t>(j * cols + i), b = a + 1, c = a + static_cast<uint32_t>(cols), d = c + 1;
            for (uint32_t t : {a, vote < 0 ? c : b, vote < 0 ? b : c, b, vote < 0 ? c : d, vote < 0 ? d : c}) m.ix.push_back(t);
        }
    }
    // A flat end, from the points of its edge.
    void cap(const std::vector<glm::vec3>& edge, glm::vec3 n) {
        glm::vec3 mid(0);
        for (glm::vec3 e : edge) mid += e / f(static_cast<int>(edge.size()));
        const uint32_t base = static_cast<uint32_t>(m.v.size());
        put(mid, n);
        for (glm::vec3 e : edge) put(e, n);
        const bool turn = glm::dot(glm::cross(edge[1] - mid, edge[2] - mid), n) < 0;
        for (uint32_t i = 0; i < edge.size(); ++i) { const uint32_t a = base + 1 + i, b = base + 1 + (i + 1) % static_cast<uint32_t>(edge.size()); for (uint32_t t : {base, turn ? b : a, turn ? a : b}) m.ix.push_back(t); }
    }
    // A round bar from a to b, thinner or thicker at its end.
    void rod(glm::vec3 a, glm::vec3 b, float ra, float rb, int sides = 10) {
        const glm::vec3 way = glm::normalize(b - a), u = glm::normalize(glm::cross(way, std::abs(way.y) > 0.9f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0))), w = glm::cross(way, u);
        auto ring = [&](float t, float r, int i) { const float q = 2 * kPi * f(i) / f(sides); return glm::mix(a, b, t) + (u * std::cos(q) + w * std::sin(q)) * r; };
        sheet(2, sides + 1, [&](int j, int i) { return ring(f(j), j ? rb : ra, i); }, [&](glm::vec3 p) { return a + way * glm::dot(p - a, way); }, true);
        for (int e = 0; e < 2; ++e) { std::vector<glm::vec3> edge; for (int i = 0; i < sides; ++i) edge.push_back(ring(f(e), e ? rb : ra, i)); cap(edge, e ? way : -way); }
    }
    // Spun around a line along x: how thick it is at each place, from the back to the front.
    void spin(glm::vec3 axis, const std::vector<glm::vec2>& line, int sides = 28, bool inside = false) {
        sheet(static_cast<int>(line.size()), sides + 1, [&](int j, int i) { const float q = 2 * kPi * f(i) / f(sides); const glm::vec2 l = line[static_cast<size_t>(j)]; return axis + glm::vec3(l.x, std::cos(q) * l.y, std::sin(q) * l.y); },
              [&](glm::vec3 p) { const glm::vec3 c(p.x, axis.y, axis.z); return inside ? p + (p - c) : c; }, true);
    }
    void block(glm::vec3 c, glm::vec3 s) {
        for (int k = 0; k < 3; ++k) for (float e : {-1.0f, 1.0f}) {
            std::vector<glm::vec3> edge;
            for (glm::vec2 q : {glm::vec2(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) { glm::vec3 p(0); p[k] = e; p[(k + 1) % 3] = q.x; p[(k + 2) % 3] = q.y; edge.push_back(c + p * s * 0.5f); }
            glm::vec3 n(0);
            n[k] = e;
            cap(edge, n);
        }
    }
};

// Flat plates between rings with equally many corners, and a lid on both ends: hulls and turrets of welded steel.
using Ring = std::vector<glm::vec3>;
void plates(Skin& k, const std::vector<Ring>& rings) {
    glm::vec3 mid(0);
    for (const Ring& r : rings) for (glm::vec3 p : r) mid += p / f(static_cast<int>(rings.size() * r.size()));
    auto face = [&](const Ring& e) {
        glm::vec3 n(0), c(0);
        for (size_t i = 0; i < e.size(); ++i) { n += glm::cross(e[i], e[(i + 1) % e.size()]); c += e[i] / f(static_cast<int>(e.size())); }
        if (glm::dot(n, n) > 1e-12f) k.cap(e, glm::normalize(glm::dot(n, c - mid) < 0 ? -n : n));
    };
    face(rings.front());
    for (size_t j = 0; j + 1 < rings.size(); ++j) for (size_t i = 0; i < rings[j].size(); ++i) { const size_t n = (i + 1) % rings[j].size(); face({rings[j][i], rings[j][n], rings[j + 1][n], rings[j + 1][i]}); }
    face(rings.back());
}
// A shape seen from the side, `w` wide to both sides of z, with its long edges cut off.
void slab(Skin& k, const std::vector<glm::vec2>& side, float z, float w, float cut) {
    glm::vec2 mid(0);
    for (glm::vec2 s : side) mid += s / f(static_cast<int>(side.size()));
    std::vector<Ring> rings;
    for (float e : {-1.0f, -0.5f, 0.5f, 1.0f}) {
        Ring r;
        const bool end = std::abs(e) > 0.9f;
        for (glm::vec2 s : side) { const glm::vec2 q = end ? s + glm::sign(mid - s) * glm::min(glm::abs(mid - s), glm::vec2(cut)) : s; r.push_back({q.x, q.y, z + std::copysign(end ? w : w - cut, e)}); }
        rings.push_back(r);
    }
    plates(k, rings);
}

// ---------------------------------------------------------------- bodies
struct Station { float x, wide, high, y, round; };           // half its width and height, its middle, and 2 for an ellipse or more for a box with round corners
using Hull = std::vector<Station>;
Station at(const Hull& h, float x) {
    size_t i = 0;
    while (i + 2 < h.size() && x > h[i + 1].x) ++i;
    const Station &a = h[i ? i - 1 : 0], &b = h[i], &c = h[i + 1], &d = h[std::min(i + 2, h.size() - 1)];
    const float w = c.x - b.x, t = std::clamp((x - b.x) / w, 0.0f, 1.0f), t2 = t * t, t3 = t2 * t;
    auto curve = [&](float Station::*k) {
        // Slopes that never let the curve swing past its points.
        auto slope = [&](float l, float r) { return l * r <= 0 ? 0.0f : 2 * l * r / (l + r); };
        const float mid = (c.*k - b.*k) / w, m0 = i ? slope((b.*k - a.*k) / (b.x - a.x), mid) : mid, m1 = i + 2 < h.size() ? slope(mid, (d.*k - c.*k) / (d.x - c.x)) : mid;
        return (2 * t3 - 3 * t2 + 1) * b.*k + (t3 - 2 * t2 + t) * m0 * w + (3 * t2 - 2 * t3) * c.*k + (t3 - t2) * m1 * w;
    };
    return {x, curve(&Station::wide), curve(&Station::high), curve(&Station::y), curve(&Station::round)};
}
// The point of the hull at x and angle q, which is 0 on top and grows towards +z.
glm::vec3 on(const Hull& h, float x, float q, float lift = 0) {
    const Station s = at(h, x);
    return {x, s.y + (s.high + lift) * power(std::cos(q), 2 / s.round), (s.wide + lift) * power(std::sin(q), 2 / s.round)};
}
// A length of it. The ends of the whole thing are drawn finer.
void length(Skin& k, const Hull& h, float x0, float x1, int rows, float q0 = 0, float q1 = 2 * kPi, int cols = 65) {
    const bool nose = x1 >= h.back().x - 0.01f, tail = x0 <= h.front().x + 0.01f, all = q1 - q0 > 6.28f;
    auto X = [&](int j) { const float t = f(j) / f(rows - 1); return glm::mix(x0, x1, nose ? std::sin(t * kHalf) : tail ? 1 - std::cos(t * kHalf) : t); };
    k.sheet(rows, cols, [&](int j, int i) { return on(h, X(j), glm::mix(q0, q1, f(i) / f(cols - 1))); }, [&](glm::vec3 p) { return glm::vec3(p.x, at(h, p.x).y, 0); }, all);
    if (all) for (int e = 0; e < 2; ++e) if (!(e ? nose : tail)) {
        std::vector<glm::vec3> edge;
        for (int i = 0; i + 1 < cols; ++i) edge.push_back(on(h, e ? x1 : x0, 2 * kPi * f(i) / f(cols - 1)));
        k.cap(edge, {e ? 1.0f : -1.0f, 0, 0});
    }
}
// Something flat laid on the hull: a window with round corners, and a pane with four corners (x, angle).
void window(Skin& k, const Hull& h, glm::vec2 mid, glm::vec2 half, float lift, float round = 4) {
    k.sheet(4, 25, [&](int j, int i) {
        const float a = 2 * kPi * f(i) / 24, r = f(j) / 3;
        return on(h, mid.x + half.x * r * power(std::cos(a), 2 / round), mid.y + half.y * r * power(std::sin(a), 2 / round), lift);
    }, [&](glm::vec3 p) { return glm::vec3(p.x, at(h, p.x).y, 0); }, true);
}
void pane(Skin& k, const Hull& h, glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 d, float lift) {      // back low, front low, front high, back high
    k.sheet(6, 8, [&](int j, int i) { const float u = f(i) / 7, v = f(j) / 5; const glm::vec2 p = glm::mix(glm::mix(a, b, u), glm::mix(d, c, u), v); return on(h, p.x, p.y, lift); }, [&](glm::vec3 p) { return glm::vec3(p.x, at(h, p.x).y, 0); });
}

// ---------------------------------------------------------------- wings and fins
// Straight edges from the root to the tip. `s` runs along the wing.
struct Plan { float s0, front0, back0, thick0, s1, front1, back1, thick1; };
float profile(float x) { return 5 * (0.2969f * std::sqrt(x) - 0.1260f * x - 0.3516f * x * x + 0.2843f * x * x * x - 0.1036f * x * x * x * x); }      // the usual section, as thick as one
// Lays a point of the section somewhere: x along the aircraft, y across the wing, s along it.
using Lay = std::function<glm::vec3(float x, float y, float s)>;
void wing(Skin& k, const Plan& p, float from, float to, int rows, const Lay& lay, bool tip) {
    constexpr int cols = 33;
    auto point = [&](float s, int i) {
        const float t = std::clamp((s - p.s0) / (p.s1 - p.s0), 0.0f, 1.0f), a = 2 * kPi * f(i) / (cols - 1), x = 0.5f + 0.5f * std::cos(a);      // from the back over the top to the front
        const float front = glm::mix(p.front0, p.front1, t), back = glm::mix(p.back0, p.back1, t), thick = glm::mix(p.thick0, p.thick1, t);
        return lay(glm::mix(front, back, x), thick * (profile(x) * (std::sin(a) > 0 ? 1.15f : -0.85f)), s);
    };
    auto core = [&](glm::vec3) { return point((from + to) * 0.5f, 16) * 0.6f + point((from + to) * 0.5f, 0) * 0.4f; };
    k.sheet(rows, cols, [&](int j, int i) { return point(glm::mix(from, to, f(j) / f(rows - 1)), i); }, core, true);
    for (int e = 0; e < 2; ++e) {
        std::vector<glm::vec3> edge;
        for (int i = 0; i + 1 < cols; ++i) edge.push_back(point(e ? to : from, i));
        k.cap(edge, glm::normalize(lay(0, 0, e ? to : from) - lay(0, 0, e ? from : to)));
    }
    (void)tip;
}
Lay flat(float side, float y, float rise = 0) { return [=](float x, float up, float s) { return glm::vec3(x, y + rise * s + up, side * s); }; }
Lay upright(float z, float lean = 0) { return [=](float x, float up, float s) { return glm::vec3(x, s, z + lean * s + up); }; }

// ---------------------------------------------------------------- engines and legs
void nacelle(Skin& paint, Skin& dark, glm::vec3 c, float x0, float x1, float r, bool plug) {      // c: any point of its axis
    const glm::vec3 a(0, c.y, c.z);
    const float len = x1 - x0;
    paint.spin(a, {{x0, r * 0.74f}, {x0 + len * 0.12f, r * 0.82f}, {x0 + len * 0.35f, r * 0.96f}, {x0 + len * 0.6f, r * 1.03f}, {x0 + len * 0.82f, r * 1.02f}, {x0 + len * 0.94f, r * 0.97f}, {x1 - 0.02f, r * 0.92f}, {x1, r * 0.87f}, {x1 - 0.03f, r * 0.83f}, {x1 - 0.14f, r * 0.80f}, {x1 - 0.5f * r, r * 0.82f}});
    dark.spin(a, {{x1 - 0.5f * r, r * 0.82f}, {x1 - 0.95f * r, r * 0.82f}}, 28, true);
    const float fan = x1 - 0.95f * r;
    std::vector<glm::vec3> edge;
    for (int i = 0; i < 28; ++i) edge.push_back(a + glm::vec3(fan, std::cos(2 * kPi * f(i) / 28) * r * 0.82f, std::sin(2 * kPi * f(i) / 28) * r * 0.82f));
    dark.cap(edge, {1, 0, 0});
    for (int i = 0; i < 18; ++i) {                                                               // blades, twisted along their length
        const float q = 2 * kPi * f(i) / 18;
        dark.sheet(4, 2, [&](int j, int e) {
            const float d = glm::mix(0.24f, 0.80f, f(j) / 3) * r, turn = glm::mix(0.4f, 1.1f, f(j) / 3), w = 0.085f * r * (e ? 1.0f : -1.0f) * (1 + f(j) * 0.25f), b = q + w * std::sin(turn) / d * 1.2f;
            return a + glm::vec3(fan + 0.10f * r + w * std::cos(turn), std::cos(b) * d, std::sin(b) * d);
        }, [&](glm::vec3 p) { return p - glm::vec3(1, 0, 0); });
    }
    dark.spin(a, {{fan, r * 0.25f}, {fan + 0.14f * r, r * 0.23f}, {fan + 0.32f * r, r * 0.13f}, {fan + 0.40f * r, 0.0f}}, 16);
    dark.spin(a, {{x0 + 0.02f, r * 0.73f}, {x0 + 0.45f * r, r * 0.62f}, {x0 + 0.5f * r, 0.0f}}, 24, true);          // the pipe at the back
    if (plug) dark.spin(a, {{x0 - 0.50f * r, 0.0f}, {x0 - 0.30f * r, r * 0.12f}, {x0, r * 0.30f}, {x0 + 0.45f * r, r * 0.40f}}, 16);
}
void pylon(Skin& k, glm::vec3 low, float front, float back, float top, float lean) {              // between an engine and the wing above it
    wing(k, {low.y, front, back, 0.10f, top, front - lean, back - lean, 0.10f}, low.y, top, 3, upright(low.z), false);
}
void leg(Skin& k, glm::vec3 foot, float top, float r, float axle) {
    k.rod({foot.x, foot.y, foot.z}, {foot.x, glm::mix(foot.y, top, 0.55f), foot.z}, r * 0.62f, r * 0.62f);
    k.rod({foot.x, glm::mix(foot.y, top, 0.45f), foot.z}, {foot.x, top, foot.z}, r, r);
    k.rod({foot.x - 0.05f, glm::mix(foot.y, top, 0.5f), foot.z}, {foot.x - 0.7f * (top - foot.y), top, foot.z}, r * 0.4f, r * 0.4f, 6);
    if (axle > 0) k.rod(foot - glm::vec3(0, 0, axle), foot + glm::vec3(0, 0, axle), r * 0.55f, r * 0.55f, 8);
}

// ---------------------------------------------------------------- the aircraft
const Hull kAirliner{{-12.75f, 0.0f, 0.0f, 3.98f, 2}, {-12.6f, 0.10f, 0.13f, 3.96f, 2}, {-11.9f, 0.30f, 0.38f, 3.86f, 2}, {-10.4f, 0.74f, 0.82f, 3.56f, 2}, {-8.6f, 1.13f, 1.18f, 3.25f, 2}, {-6.6f, 1.39f, 1.41f, 3.05f, 2}, {-4.8f, 1.45f, 1.45f, 3.0f, 2}, {6.4f, 1.45f, 1.45f, 3.0f, 2},
    {7.9f, 1.39f, 1.39f, 2.98f, 2}, {9.0f, 1.19f, 1.18f, 2.91f, 2}, {9.9f, 0.86f, 0.84f, 2.79f, 2}, {10.45f, 0.53f, 0.51f, 2.70f, 2}, {10.75f, 0.27f, 0.26f, 2.66f, 2}, {10.88f, 0.0f, 0.0f, 2.65f, 2}};
const Hull kBomber{{-10.4f, 0.0f, 0.0f, 2.80f, 2}, {-10.2f, 0.10f, 0.13f, 2.78f, 2}, {-9.3f, 0.33f, 0.40f, 2.68f, 2}, {-7.5f, 0.66f, 0.72f, 2.50f, 2.2f}, {-5.5f, 0.88f, 0.90f, 2.36f, 2.4f}, {-3.0f, 0.95f, 0.95f, 2.30f, 2.5f}, {5.0f, 0.95f, 0.97f, 2.30f, 2.5f}, {6.6f, 0.88f, 1.02f, 2.34f, 2.3f},
    {7.7f, 0.70f, 0.82f, 2.26f, 2.1f}, {8.6f, 0.44f, 0.48f, 2.14f, 2}, {9.2f, 0.20f, 0.21f, 2.06f, 2}, {9.42f, 0.0f, 0.0f, 2.04f, 2}};
const Hull kJet{{-4.2f, 0.50f, 0.46f, 1.70f, 2.6f}, {-2.6f, 0.62f, 0.53f, 1.70f, 3.0f}, {-0.5f, 0.64f, 0.56f, 1.70f, 3.0f}, {1.6f, 0.56f, 0.57f, 1.72f, 2.6f}, {3.2f, 0.48f, 0.50f, 1.72f, 2.2f}, {4.6f, 0.36f, 0.36f, 1.68f, 2}, {5.8f, 0.21f, 0.20f, 1.64f, 2}, {6.6f, 0.08f, 0.08f, 1.62f, 2}, {6.85f, 0.0f, 0.0f, 1.62f, 2}};
const Hull kCopter{{-7.05f, 0.10f, 0.12f, 2.02f, 2}, {-5.0f, 0.17f, 0.19f, 1.94f, 2}, {-3.2f, 0.25f, 0.29f, 1.86f, 2}, {-2.5f, 0.42f, 0.45f, 1.74f, 2.1f}, {-1.8f, 0.74f, 0.74f, 1.56f, 2.6f}, {-1.0f, 0.87f, 0.86f, 1.48f, 3.0f}, {0.2f, 0.86f, 0.86f, 1.48f, 2.8f}, {1.0f, 0.77f, 0.79f, 1.42f, 2.4f},
    {1.6f, 0.61f, 0.62f, 1.31f, 2.2f}, {2.05f, 0.40f, 0.39f, 1.20f, 2}, {2.32f, 0.17f, 0.17f, 1.13f, 2}, {2.40f, 0.0f, 0.0f, 1.11f, 2}};

bool named(const VehicleModel::Piece& p, const char* n) { return std::string_view(p.name) == n; }

void airliner(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float x0 = p.at.x - p.size.x * 0.5f, x1 = p.at.x + p.size.x * 0.5f, side = p.at.z < 0 ? -1.0f : 1.0f, z = std::abs(p.at.z);
    const Hull& h = kAirliner;
    if (named(p, "Airliner")) {
        length(k, h, x0, x1, 9);
        // The belly between the wings.
        k.sheet(15, 25, [&](int j, int i) { const float t = f(j) / 14 * 2 - 1, q = glm::mix(kPi * 0.62f, kPi * 1.38f, f(i) / 24), l = 0.16f * std::sqrt(std::max(0.0f, 1 - t * t)) * std::sin(f(i) / 24 * kPi) - 0.004f; return on(h, 0.8f + 4.0f * t, q, l); }, [&](glm::vec3 c) { return glm::vec3(c.x, 3, 0); });
    } else if (named(p, "Airliner front")) {
        length(k, h, x0, x1, 9);
        leg(dark, {7.6f, 0.45f, 0}, 1.75f, 0.085f, 0.36f);
        for (float e : {-1.0f, 1.0f}) dark.block({7.6f, 1.50f, e * 0.36f}, {1.3f, 0.42f, 0.03f});         // the doors of the wheel well
    } else if (named(p, "Airliner nose")) length(k, h, x0, h.back().x, 14);
    else if (named(p, "Airliner tail")) length(k, h, x0 < -11 ? h.front().x : x0, x1, 10);
    else if (named(p, "Cockpit")) {
        // Six panes around the nose, with posts between them.
        for (float e : {-1.0f, 1.0f}) {
            pane(k, h, {9.72f, e * 0.03f}, {10.12f, e * 0.04f}, {10.10f, e * 0.55f}, {9.70f, e * 0.42f}, 0.018f);
            pane(k, h, {9.68f, e * 0.48f}, {10.07f, e * 0.62f}, {9.92f, e * 1.12f}, {9.55f, e * 0.92f}, 0.018f);
            pane(k, h, {9.50f, e * 0.96f}, {9.86f, e * 1.17f}, {9.50f, e * 1.38f}, {9.18f, e * 1.13f}, 0.018f);
        }
    } else if (named(p, "Cabin window")) for (float dx : {-0.35f, 0.35f}) window(k, h, {p.at.x + dx, side * 1.405f}, {0.125f, 0.125f}, 0.018f, 3.2f);
    else if (named(p, "Blue stripe")) {
        k.sheet(9, 73, [&](int j, int i) {                                                       // it sweeps up at the tail
            const float x = glm::mix(-12.0f, 9.6f, f(i) / 72), up = glm::smoothstep(-5.5f, -11.5f, x), q = glm::mix(1.76f, 1.02f, up), w = glm::mix(0.055f, 0.42f, up) * glm::smoothstep(9.7f, 8.4f, x) + 0.004f;
            return on(h, x, side * (q + w * (f(j) / 4 - 1)), 0.020f);
        }, [&](glm::vec3 c) { return glm::vec3(c.x, at(h, c.x).y, 0); });
    } else if (named(p, "Cabin door")) {
        window(k, h, {7.9f, side * 1.50f}, {0.40f, 0.52f}, 0.034f, 7);
        window(dark, h, {7.9f, side * 1.50f}, {0.42f, 0.535f}, 0.027f, 7);
        window(dark, h, {7.9f, side * 1.34f}, {0.10f, 0.11f}, 0.042f, 3);
    } else if (named(p, "Tail fin")) {
        const Lay up = upright(0);
        wing(k, {4.35f, -8.65f, -12.1f, 0.30f, 7.95f, -11.25f, -12.95f, 0.15f}, 3.9f, 7.95f, 8, up, true);
        wing(k, {3.9f, -6.9f, -11.0f, 0.12f, 5.25f, -9.35f, -11.0f, 0.10f}, 3.9f, 5.25f, 5, up, true);       // the fillet in front of it
    } else if (named(p, "Tail wing")) wing(k, {0.4f, -9.55f, -11.75f, 0.24f, 4.15f, -11.45f, -12.55f, 0.10f}, 0.4f, 4.15f, 6, flat(side, 3.52f, 0.07f), true);
    else if (named(p, "Wing")) {
        const Plan inner{1.0f, 3.95f, -1.75f, 0.68f, 5.45f, 1.42f, -1.95f, 0.36f}, outer{5.45f, 1.42f, -1.95f, 0.36f, 13.05f, -1.95f, -3.20f, 0.13f};
        const float y = 2.02f, rise = 0.062f;
        if (z < 5.45f) {
            wing(k, inner, 1.0f, 5.45f, 7, flat(side, y, rise), false);
            for (float x : {-0.6f, -1.9f}) dark.rod({x, 0.52f, side * 1.95f}, {x, 0.52f, side * 2.65f}, 0.07f, 0.07f, 8);
            dark.rod({-0.5f, 0.52f, side * 2.3f}, {-2.0f, 0.52f, side * 2.3f}, 0.08f, 0.08f, 8);
            leg(dark, {-1.25f, 0.52f, side * 2.3f}, 2.1f, 0.13f, 0);
            for (float s : {2.9f, 5.0f}) k.spin({0, y + rise * s - 0.17f, side * s}, {{-2.65f, 0}, {-2.4f, 0.06f}, {-1.7f, 0.11f}, {-0.9f, 0.09f}, {-0.2f, 0}}, 12);       // the rails of the flaps
        } else if (z < 9.45f) {
            wing(k, outer, 5.45f, 9.45f, 6, flat(side, y, rise), false);
            k.spin({0, y + rise * 7.6f - 0.12f, side * 7.6f}, {{-3.15f, 0}, {-2.9f, 0.05f}, {-2.3f, 0.09f}, {-1.6f, 0.07f}, {-1.0f, 0}}, 12);
        } else {
            wing(k, outer, 9.45f, 13.05f, 6, flat(side, y, rise), false);
            // It bends up at the end.
            const float zt = 13.05f, yt = y + rise * zt;
            wing(k, {0, -1.95f, -3.20f, 0.13f, 1.6f, -3.10f, -3.75f, 0.06f}, 0, 1.6f, 12, [=](float x, float up, float s) {
                const float a = std::min(s / 0.45f, 1.0f) * 1.30f, r = 0.45f / 1.30f, over = std::max(0.0f, s - 0.45f);
                return glm::vec3(x, yt + r * (1 - std::cos(a)) + over * std::sin(a) + up * std::cos(a), side * (zt + r * std::sin(a) + over * std::cos(a) - up * std::sin(a)));
            }, true);
        }
    } else if (named(p, "Jet engine")) {
        nacelle(k, dark, p.at, 0.45f, 3.35f, 0.70f, true);
        pylon(k, {0, 1.95f, p.at.z}, 2.55f, -0.2f, 2.38f, 0.35f);
    }
}

void bomber(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float x0 = p.at.x - p.size.x * 0.5f, x1 = p.at.x + p.size.x * 0.5f, side = p.at.z < 0 ? -1.0f : 1.0f, z = std::abs(p.at.z);
    const Hull& h = kBomber;
    if (named(p, "Bomber")) {
        length(k, h, x0, x1, 9);
        for (float e : {-1.0f, 1.0f}) dark.block({0.5f, 1.335f, e * 0.42f}, {5.0f, 0.02f, 0.03f});          // the doors of the bomb bay
        for (float x : {-2.0f, 0.5f, 3.0f}) dark.block({x, 1.335f, 0}, {0.03f, 0.02f, 0.84f});
        for (float e : {-1.0f, 1.0f}) { leg(dark, {-2.35f, 0.52f, e * 1.42f}, 1.75f, 0.12f, 0); dark.rod({-1.5f, 0.52f, e * 1.42f}, {-3.2f, 0.52f, e * 1.42f}, 0.08f, 0.08f, 8); }
    } else if (named(p, "Bomber front")) { length(k, h, x0, x1, 10); leg(dark, {6.6f, 0.45f, 0}, 1.5f, 0.08f, 0.36f); }
    else if (named(p, "Bomber nose")) length(k, h, x0, h.back().x, 12);
    else if (named(p, "Bomber tail")) length(k, h, h.front().x, x1, 14);
    else if (named(p, "Cockpit")) for (float e : {-1.0f, 1.0f}) {
        pane(k, h, {7.05f, e * 0.04f}, {7.80f, e * 0.05f}, {7.72f, e * 0.62f}, {7.02f, e * 0.52f}, 0.018f);
        pane(k, h, {6.98f, e * 0.58f}, {7.68f, e * 0.70f}, {7.36f, e * 1.16f}, {6.80f, e * 0.96f}, 0.018f);
        pane(k, h, {6.20f, e * 0.62f}, {6.88f, e * 0.60f}, {6.72f, e * 0.98f}, {6.25f, e * 0.98f}, 0.018f);
    } else if (named(p, "Tail fin")) {
        wing(k, {3.0f, -6.95f, -9.7f, 0.26f, 5.95f, -9.05f, -10.6f, 0.12f}, 2.8f, 5.95f, 7, upright(0), true);
        wing(k, {2.9f, -5.3f, -9.0f, 0.10f, 3.7f, -7.5f, -9.0f, 0.08f}, 2.9f, 3.7f, 4, upright(0), true);
    } else if (named(p, "Tail wing")) wing(k, {0.3f, -7.35f, -9.5f, 0.20f, 3.6f, -9.0f, -10.2f, 0.08f}, 0.3f, 3.6f, 6, flat(side, 2.45f, 0.02f), true);
    else if (named(p, "Wing")) {
        const Plan plan{0.6f, 4.6f, -1.0f, 0.62f, 11.55f, -0.75f, -2.35f, 0.14f};
        const float from = z < 4.55f ? 0.6f : z < 8.15f ? 4.55f : 8.15f, to = z < 4.55f ? 4.55f : z < 8.15f ? 8.15f : 11.75f;
        wing(k, plan, from, to, 6, flat(side, 2.52f, -0.01f), to > 11);
        if (to > 11) k.spin({0, 2.40f, side * 11.7f}, {{-2.9f, 0}, {-2.6f, 0.07f}, {-1.5f, 0.12f}, {-0.6f, 0.11f}, {-0.1f, 0.05f}, {0.05f, 0}}, 14);
    } else if (named(p, "Jet engine")) {
        nacelle(k, dark, p.at, x0, x1 + 0.1f, p.size.y * 0.5f, false);
        pylon(k, {0, p.at.y + p.size.y * 0.42f, p.at.z}, x1 - 0.35f, x0 + 0.3f, 2.5f, 0.3f);
    }
}

// ---------------------------------------------------------------- the B-2
// One wing with twelve straight edges, all of them in one of two directions. `z` counts from the middle.
struct Flying {
    static constexpr float kSpan = 12.4f, kSweep = 0.649f, kMid = 1.75f;
    static float front(float z) { return 5.2f - kSweep * z; }
    static float back(float z) {
        if (z < 2.2f) return -5.2f + kSweep * z;                                                  // the beaver tail
        if (z < 4.4f) return -5.2f + kSweep * (4.4f - z);
        if (z < 8.21f) return -5.2f + kSweep * (z - 4.4f);
        return z < 11.7f ? 2.6f - kSweep * z : glm::mix(2.6f - kSweep * 11.7f, front(kSpan) - 0.02f, (z - 11.7f) / (kSpan - 11.7f));
    }
    static float along(float z, const std::array<float, 5>& v) {
        constexpr float at[] = {0, 1.8f, 4.4f, 8.2f, kSpan};
        size_t i = 0;
        while (i < 3 && z > at[i + 1]) ++i;
        return glm::mix(v[i], v[i + 1], glm::clamp((z - at[i]) / (at[i + 1] - at[i]), 0.0f, 1.0f));
    }
    static float ridge(float d, float half) { const float c = std::cos(kHalf * std::min(std::abs(d) / half, 1.0f)); return c * c; }
    static float height(float x, float side, bool top) {
        const float z = std::abs(side), a = front(z), b = back(z), u = glm::clamp((a - x) / std::max(a - b, 0.01f), 0.0f, 1.0f), body = 2 * profile(u);
        if (!top) return kMid - body * along(z, {0.62f, 0.55f, 0.32f, 0.13f, 0.03f});
        const float hump = 0.82f * glm::smoothstep(4.75f, 2.1f, x) * (1 - glm::smoothstep(0.4f, -4.6f, x)) * ridge(z, 1.85f);
        const float engine = 0.42f * glm::smoothstep(2.75f, 2.15f, x) * (1 - glm::smoothstep(0.0f, -3.1f, x)) * std::pow(ridge(z - 2.9f, 1.25f), 0.6f);
        return kMid + body * along(z, {0.55f, 0.50f, 0.36f, 0.17f, 0.04f}) + std::max(hump, engine) + 0.35f * std::min(hump, engine);
    }
    static glm::vec3 on(float x, float z, bool top, float lift) { return {x, height(x, z, top) + (top ? lift : -lift), z}; }
    static glm::vec3 normal(float x, float z, bool top) {
        constexpr float e = 0.03f;
        const float a = std::max(back(std::abs(z)) + 2 * e, std::min(x, front(std::abs(z)) - 2 * e));      // the edges are sharp
        const float dx = (height(a + e, z, top) - height(a - e, z, top)) / (2 * e), dz = (height(a, z + e, top) - height(a, z - e, top)) / (2 * e);
        return glm::normalize(top ? glm::vec3(-dx, 1, -dz) : glm::vec3(dx, -1, dz));
    }
};
// A patch of it: `across` columns from z0 to z1, and `rows` from the back to the front, wherever that is there.
void patch(Skin& k, float z0, float z1, int across, int rows, bool top, float lift, const std::function<glm::vec2(float z)>& reach) {
    const uint32_t base = static_cast<uint32_t>(k.m.v.size());
    for (int j = 0; j < rows; ++j) for (int i = 0; i <= across; ++i) {
        const float z = glm::mix(z0, z1, f(i) / f(across)), t = 0.5f - 0.5f * std::cos(kPi * f(j) / f(rows - 1));
        const glm::vec2 r = reach(z);
        const float x = glm::mix(r.x, r.y, t);
        k.put(Flying::on(x, z, top, lift), Flying::normal(x, z, top));
    }
    const uint32_t w = static_cast<uint32_t>(across + 1);
    for (uint32_t j = 0; j + 1 < static_cast<uint32_t>(rows); ++j) for (uint32_t i = 0; i + 1 < w; ++i) {
        const uint32_t a = base + j * w + i, b = a + 1, c = a + w, d = c + 1;                       // z to the right, x up: seen from above that turns clockwise
        const bool turn = top == (z1 > z0);
        for (uint32_t t : {a, turn ? b : c, turn ? c : b, b, turn ? d : c, turn ? c : d}) k.m.ix.push_back(t);
    }
}
void stealth(const VehicleModel::Piece& real, Skin k, Skin dark) {
    VehicleModel::Piece p = real;
    for (glm::vec3* v : {&p.at, &p.size, &k.at, &k.size, &dark.at, &dark.size}) *v /= kStealthSize;
    const float x0 = p.at.x - p.size.x * 0.5f, x1 = p.at.x + p.size.x * 0.5f, side = p.at.z < 0 ? -1.0f : 1.0f, z = std::abs(p.at.z);
    constexpr float kBody = 1.8f;
    // A thin dark line, from one point to the other as seen from above.
    auto line = [&](glm::vec2 a, glm::vec2 b, bool top, float wide = 0.035f) {
        const glm::vec2 way = glm::normalize(b - a), out = glm::vec2(-way.y, way.x) * wide * 0.5f;
        const int n = 2 + static_cast<int>(glm::length(b - a) / 0.25f);
        const uint32_t base = static_cast<uint32_t>(dark.m.v.size());
        for (int i = 0; i < n; ++i) for (float e : {-1.0f, 1.0f}) { const glm::vec2 q = glm::mix(a, b, f(i) / f(n - 1)) + out * e; dark.put(Flying::on(q.x, q.y, top, 0.012f), Flying::normal(q.x, q.y, top)); }
        for (uint32_t i = 0; i + 1 < static_cast<uint32_t>(n); ++i) { const uint32_t v = base + 2 * i; for (uint32_t t : {v, v + 1, v + 2, v + 1, v + 3, v + 2, v, v + 2, v + 1, v + 1, v + 2, v + 3}) dark.m.ix.push_back(t); }      // from both sides
    };
    // Where a neighbour has come off, one looks at a flat cut.
    auto cut = [&](glm::vec2 a, glm::vec2 b, glm::vec3 n) {
        std::vector<glm::vec3> edge;
        for (int i = 0; i <= 14; ++i) { const glm::vec2 q = glm::mix(a, b, f(i) / 14); edge.push_back(Flying::on(q.x, q.y, true, -0.002f)); }
        for (int i = 14; i >= 0; --i) { const glm::vec2 q = glm::mix(a, b, f(i) / 14); edge.push_back(Flying::on(q.x, q.y, false, -0.004f)); }
        dark.cap(edge, n);
    };
    if (named(p, "Wing")) {
        const float from = z < 4 ? kBody : z < 8 ? 4.4f : 8.21f, to = z < 4 ? 4.4f : z < 8 ? 8.21f : Flying::kSpan;
        auto reach = [](float s) { return glm::vec2(Flying::back(std::abs(s)), Flying::front(std::abs(s))); };
        const float notch = 2.2f, tip = 11.7f;
        std::vector<float> stops{from, to};
        if (from < notch) stops = {from, notch, to};
        if (to > tip) stops = {from, tip, to};
        for (size_t i = 0; i + 1 < stops.size(); ++i) for (bool top : {true, false}) patch(k, side * stops[i], side * stops[i + 1], stops[i + 1] - stops[i] < 1 ? 4 : 14, 26, top, 0, reach);
        cut({Flying::back(from), side * from}, {Flying::front(from), side * from}, {0, 0, -side});
        if (to < 12) cut({Flying::back(to), side * to}, {Flying::front(to), side * to}, {0, 0, side});
        for (bool top : {true, false}) {
            line({Flying::front(from) - 0.45f, side * from}, {Flying::front(to) - (to > 12 ? 0.25f : 0.45f), side * to}, top);          // the leading edge is another material
            if (from > 8) { line({Flying::back(8.6f) + 0.75f, side * 8.6f}, {Flying::back(11.5f) + 0.75f, side * 11.5f}, top); for (float s : {8.6f, 10.05f, 11.5f}) line({Flying::back(s) + 0.02f, side * s}, {Flying::back(s) + 0.75f, side * s}, top); }
            else if (from > 4) { line({Flying::back(4.75f) + 0.65f, side * 4.75f}, {Flying::back(7.6f) + 0.65f, side * 7.6f}, top); for (float s : {4.75f, 6.2f, 7.6f}) line({Flying::back(s) + 0.02f, side * s}, {Flying::back(s) + 0.65f, side * s}, top); }
        }
        if (from < 4) {
            // The mouth of the engine, with teeth, and the flat pipe behind it.
            patch(dark, side * 2.10f, side * 3.70f, 32, 6, true, 0.02f, [&](float s) { const float q = (std::abs(s) - 2.10f) / 0.8f, saw = std::abs(q - std::floor(q) - 0.5f) * 2; return glm::vec2(2.16f, 2.46f + 0.26f * saw); });
            patch(dark, side * 2.30f, side * 3.50f, 10, 6, true, 0.015f, [&](float s) { const float q = std::abs(std::abs(s) - 2.90f); return glm::vec2(-3.35f, -1.55f - 0.6f * q); });
            for (float x : {-1.1f, -2.3f}) dark.rod({x, 0.50f, side * 2.28f}, {x, 0.50f, side * 2.72f}, 0.09f, 0.09f, 8);
            dark.rod({-0.95f, 0.50f, side * 2.5f}, {-2.45f, 0.50f, side * 2.5f}, 0.08f, 0.08f, 8);
            leg(dark, {-1.7f, 0.50f, side * 2.5f}, 1.45f, 0.11f, 0);
            dark.block({-1.7f, 1.12f, side * 3.08f}, {1.9f, 0.62f, 0.04f});                       // the door of the wheel well
        }
    } else if (named(p, "Cockpit")) {
        // Four big panes around the front of the hump.
        auto glass = [&](glm::vec2 a, glm::vec2 b, glm::vec2 c, glm::vec2 d) {                     // (x, z): back inside, front inside, front outside, back outside
            k.sheet(7, 9, [&](int j, int i) { const float u = f(i) / 8, v = f(j) / 6; const glm::vec2 q = glm::mix(glm::mix(a, b, u), glm::mix(d, c, u), v); return Flying::on(q.x, q.y, true, 0.02f); }, [](glm::vec3 c) { return c - glm::vec3(0.3f, 0.6f, 0); });
        };
        for (float e : {-1.0f, 1.0f}) {
            glass({2.72f, e * 0.04f}, {3.42f, e * 0.04f}, {3.24f, e * 0.62f}, {2.62f, e * 0.52f});
            glass({2.55f, e * 0.58f}, {3.16f, e * 0.69f}, {2.52f, e * 1.06f}, {2.02f, e * 0.84f});
        }
    } else {
        // The middle: a length of it, from edge to edge.
        const bool nose = named(p, "B-2 nose"), tail = named(p, "B-2 tail");
        const float lo = tail ? -9.0f : nose ? x1 - p.size.x : x0, hi = nose ? 9.0f : tail ? -3.45f : x1;
        const float most = nose ? (5.2f - lo) / Flying::kSweep : tail ? (hi + 5.2f) / Flying::kSweep : kBody, wide = std::min(kBody, most - 0.002f);
        auto reach = [&](float s) { const float b = std::max(lo, Flying::back(std::abs(s))); return glm::vec2(b, std::max(b, std::min(hi, Flying::front(std::abs(s))))); };
        for (float e : {-1.0f, 1.0f}) for (bool top : {true, false}) patch(k, 0, e * wide, 14, nose || tail ? 12 : 30, top, 0, reach);
        if (!tail) cut({lo, -wide}, {lo, wide}, {-1, 0, 0});
        if (!nose) cut({hi, -wide}, {hi, wide}, {1, 0, 0});
        if (!nose && !tail) {
            for (float e : {-1.0f, 1.0f}) {
                cut({lo, e * kBody}, {hi, e * kBody}, {0, 0, e});
                line({1.7f, e * 0.08f}, {-2.2f, e * 0.08f}, false);                               // the doors of the two bomb bays
                line({1.7f, e * 1.15f}, {-2.2f, e * 1.15f}, false);
                line({1.7f, e * 0.08f}, {1.7f, e * 1.15f}, false);
                line({-2.2f, e * 0.08f}, {-2.2f, e * 1.15f}, false);
            }
            leg(dark, {3.0f, 0.42f, 0}, 1.45f, 0.08f, 0.32f);
            for (float e : {-1.0f, 1.0f}) dark.block({3.0f, 1.12f, e * 0.45f}, {1.3f, 0.5f, 0.03f});
        } else if (nose) for (float e : {-1.0f, 1.0f}) line({4.75f, 0}, {4.75f - Flying::kSweep * (wide - 0.1f), e * (wide - 0.1f)}, true);
        else for (float e : {-1.0f, 1.0f}) line({-4.55f, 0}, {-4.55f + Flying::kSweep * 1.6f, e * 1.6f}, true);
    }
}

void jet(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float x1 = p.at.x + p.size.x * 0.5f, side = p.at.z < 0 ? -1.0f : 1.0f, z = std::abs(p.at.z);
    const Hull& h = kJet;
    if (named(p, "Fighter jet")) {
        length(k, h, -4.2f, 3.0f, 16);
        k.sheet(14, 13, [&](int j, int i) { const float t = f(j) / 13, x = glm::mix(-3.2f, 1.9f, t), q = (f(i) / 12 - 0.5f) * kPi, s = std::sin(std::pow(t, 0.8f) * kPi * 0.5f); return glm::vec3(x, 2.20f + 0.28f * s * std::cos(q), 0.26f * (0.4f + 0.6f * s) * std::sin(q)); }, [](glm::vec3 c) { return glm::vec3(c.x, 1.9f, 0); });      // the spine behind the canopy
        leg(dark, {-1.2f, 0.40f, 1.0f}, 1.5f, 0.07f, 0.12f);
        leg(dark, {-1.2f, 0.40f, -1.0f}, 1.5f, 0.07f, 0.12f);
    } else if (named(p, "Jet front")) { length(k, h, 3.0f, x1, 8); leg(dark, {3.6f, 0.34f, 0}, 1.35f, 0.06f, 0.14f); }
    else if (named(p, "Jet nose")) { length(k, h, 5.2f, h.back().x, 12); k.rod({6.8f, 1.62f, 0}, {7.5f, 1.62f, 0}, 0.022f, 0.010f, 6); }
    else if (named(p, "Canopy")) {
        auto bubble = [&](float x, float q, float lift) {
            const float t = glm::clamp((x - 0.75f) / 2.75f, 0.0f, 1.0f), s = std::pow(std::max(0.0f, std::sin(std::pow(t, 0.85f) * kPi)), 0.62f);
            return glm::vec3(x, 2.14f + 0.02f * t + (0.62f * s + lift) * std::cos(q), (0.38f * std::pow(s, 0.8f) + lift) * std::sin(q));
        };
        k.sheet(22, 17, [&](int j, int i) { return bubble(glm::mix(0.75f, 3.5f, 0.5f - 0.5f * std::cos(kPi * f(j) / 21)), (f(i) / 16 - 0.5f) * kPi, 0); }, [](glm::vec3 c) { return glm::vec3(c.x, 2.0f, 0); });
        for (float x : {2.75f, 1.25f}) dark.sheet(2, 17, [&](int j, int i) { return bubble(x + 0.07f * f(j), (f(i) / 16 - 0.5f) * kPi, 0.008f); }, [](glm::vec3 c) { return glm::vec3(c.x, 2.0f, 0); });
    } else if (named(p, "Air intake")) {
        auto duct = [&](float x, int i, float in) {
            const float t = glm::smoothstep(-3.4f, 1.4f, x), q = 2 * kPi * f(i) / 24, wide = (glm::mix(0.10f, 0.29f, t) - in), high = glm::mix(0.36f, 0.42f, t) - in;
            const glm::vec2 r(power(std::cos(q), 0.42f) * high, power(std::sin(q), 0.42f) * wide);
            return glm::vec3(x + (x > 2.5f ? 0.45f * r.x : 0), 1.62f + r.x, side * glm::mix(0.56f, 0.88f, t) + r.y);
        };
        k.sheet(12, 25, [&](int j, int i) { return duct(glm::mix(-3.4f, 2.6f, f(j) / 11), i, 0); }, [&](glm::vec3 c) { return glm::vec3(c.x, 1.62f, side * 0.70f); }, true);
        k.sheet(2, 25, [&](int j, int i) { return duct(2.6f, i, 0.035f * f(j)); }, [](glm::vec3 c) { return c - glm::vec3(1, 0, 0); }, true);
        dark.sheet(3, 25, [&](int j, int i) { const glm::vec3 c = duct(2.6f, i, j == 2 ? 0.30f : 0.035f); return j ? glm::vec3(1.9f, c.y, c.z) : c; }, [](glm::vec3 c) { return c + glm::vec3(-3, 0, 0); }, true);
        std::vector<glm::vec3> edge;
        for (int i = 0; i < 24; ++i) { const glm::vec3 c = duct(2.0f, i, 0.05f); edge.push_back({2.0f, c.y, c.z}); }
        dark.cap(edge, {1, 0, 0});
    } else if (named(p, "Tail fin")) wing(k, {1.95f, -2.35f, -4.25f, 0.14f, 3.75f, -3.75f, -4.75f, 0.05f}, 1.95f, 3.75f, 6, upright(side * 0.18f, side * 0.16f), true);
    else if (named(p, "Tail wing")) wing(k, {0.4f, -2.85f, -4.4f, 0.12f, 2.25f, -4.15f, -4.95f, 0.04f}, 0.4f, 2.25f, 6, flat(side, 1.66f), true);
    else if (named(p, "Nozzle")) {
        k.spin({0, 1.70f, 0}, {{-5.0f, 0.36f}, {-4.98f, 0.39f}, {-4.6f, 0.44f}, {-4.15f, 0.49f}, {-3.9f, 0.50f}}, 30);
        dark.spin({0, 1.70f, 0}, {{-5.0f, 0.36f}, {-4.6f, 0.38f}, {-4.2f, 0.30f}, {-4.1f, 0.0f}}, 30, true);
        for (int i = 0; i < 15; ++i) { const float q = 2 * kPi * f(i) / 15; dark.rod({-4.99f, 1.70f + 0.395f * std::cos(q), 0.395f * std::sin(q)}, {-4.2f, 1.70f + 0.49f * std::cos(q), 0.49f * std::sin(q)}, 0.010f, 0.018f, 5); }
    } else if (named(p, "Wing")) {
        const Plan inner{0.45f, 1.15f, -2.9f, 0.24f, 2.15f, -0.55f, -2.8f, 0.14f}, outer{2.15f, -0.55f, -2.8f, 0.14f, 3.75f, -1.95f, -2.75f, 0.05f};
        if (z < 2.15f) {
            wing(k, inner, 0.45f, 2.15f, 5, flat(side, 1.76f), false);
            wing(k, {0.45f, 2.9f, 0.0f, 0.10f, 0.98f, 0.9f, 0.0f, 0.06f}, 0.45f, 0.98f, 5, flat(side, 1.80f), true);      // the root reaches forward beside the cockpit
        } else {
            wing(k, outer, 2.15f, 3.75f, 5, flat(side, 1.76f), true);
            const glm::vec3 m(0, 1.76f, side * 3.84f);                                           // a missile on the tip
            k.spin(m, {{-3.3f, 0.0f}, {-3.3f, 0.065f}, {-0.95f, 0.065f}, {-0.75f, 0.045f}, {-0.62f, 0.0f}}, 12);
            for (float q : {0.785f, 2.356f, 3.927f, 5.498f}) for (float x : {-3.05f, -1.15f}) k.rod(m + glm::vec3(x, 0, 0), m + glm::vec3(x - 0.12f, std::cos(q) * 0.20f, std::sin(q) * 0.20f), 0.05f, 0.015f, 4);
        }
    }
}

void copter(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float side = p.at.z < 0 ? -1.0f : 1.0f;
    const Hull& h = kCopter;
    constexpr float door = 0.10f, sill = 1.72f;              // where the glass begins: x, and the angle on both sides
    if (named(p, "Cabin")) {
        length(k, h, -2.7f, door, 14);
        for (float e : {-1.0f, 1.0f}) {
            window(dark, h, {-0.42f, e * 1.18f}, {0.34f, 0.40f}, 0.018f, 5);
            window(dark, h, {-1.28f, e * 1.18f}, {0.34f, 0.38f}, 0.018f, 5);
            for (float x : {-0.86f, 0.04f, -1.72f}) pane(dark, h, {x - 0.010f, e * 0.70f}, {x + 0.010f, e * 0.70f}, {x + 0.010f, e * 2.25f}, {x - 0.010f, e * 2.25f}, 0.012f);      // the seams of the sliding doors
        }
        // The frame around the glass.
        for (float e : {-1.0f, 1.0f}) {
            pane(k, h, {door, e * -0.035f}, {2.05f, e * -0.05f}, {2.05f, e * 0.05f}, {door, e * 0.035f}, 0.020f);
            pane(k, h, {0.92f, 0}, {1.00f, 0}, {1.10f, e * sill}, {1.00f, e * sill}, 0.020f);
        }
    } else if (named(p, "Cockpit")) k.sheet(18, 33, [&](int j, int i) { return on(h, glm::mix(door, 2.12f, f(j) / 17), glm::mix(-sill, sill, f(i) / 32), 0.004f); }, [&](glm::vec3 c) { return glm::vec3(c.x, 1.2f, 0); });
    else if (named(p, "Helicopter") || named(p, "Nose")) {
        const bool nose = named(p, "Nose");
        const float a = nose ? 1.55f : door, b = nose ? h.back().x : 1.55f;
        k.sheet(nose ? 14 : 9, 29, [&](int j, int i) { const float t = f(j) / (nose ? 13.0f : 8.0f), x = glm::mix(a, b, nose ? std::sin(t * kHalf) : t), up = nose ? glm::smoothstep(2.05f, 2.14f, x) : 0; return on(h, x, glm::mix(glm::mix(sill - 0.03f, 0.0f, up), glm::mix(2 * kPi - sill + 0.03f, 2 * kPi, up), f(i) / 28), 0.002f); }, [&](glm::vec3 c) { return glm::vec3(c.x, at(h, c.x).y, 0); });
        if (nose) k.spin({0, 0.62f, 0}, {{1.75f, 0}, {1.80f, 0.10f}, {1.95f, 0.14f}, {2.10f, 0.10f}, {2.15f, 0}}, 14);          // the eye of the camera
        else for (float z : {-0.34f, 0.34f}) {                                                    // seats and the board with the dials
            dark.block({0.55f, 1.18f, z}, {0.46f, 0.12f, 0.46f});
            dark.block({0.34f, 1.52f, z}, {0.12f, 0.70f, 0.44f});
        }
    } else if (named(p, "Engine")) {
        k.sheet(16, 21, [&](int j, int i) {
            const float t = f(j) / 15, x = glm::mix(-2.55f, 0.15f, t), q = (f(i) / 20 - 0.5f) * kPi * 1.1f, s = std::pow(std::max(0.0f, std::sin(std::pow(t, 0.75f) * kPi)), 0.5f);
            return glm::vec3(x, 2.18f + 0.60f * s * power(std::cos(q), 0.75f), 0.55f * s * power(std::sin(q), 0.75f));
        }, [](glm::vec3 c) { return glm::vec3(c.x, 2.0f, 0); });
        for (float e : {-1.0f, 1.0f}) {
            dark.rod({-0.15f, 2.50f, e * 0.36f}, {0.03f, 2.50f, e * 0.36f}, 0.16f, 0.16f, 16);       // intakes in front, pipes behind
            dark.rod({-1.8f, 2.50f, e * 0.44f}, {-2.25f, 2.56f, e * 0.62f}, 0.13f, 0.14f, 14);
        }
        k.rod({-1.0f, 2.6f, 0}, {-1.0f, 2.92f, 0}, 0.24f, 0.13f, 16);
    } else if (named(p, "Tail boom")) length(k, h, -7.05f, -2.55f, 8, 0, 2 * kPi, 25);
    else if (named(p, "Tail fin")) {
        wing(k, {1.95f, -6.0f, -7.05f, 0.15f, 3.55f, -6.95f, -7.45f, 0.10f}, 1.95f, 3.55f, 6, upright(0), true);
        wing(k, {1.45f, -6.75f, -7.2f, 0.08f, 2.0f, -6.2f, -7.05f, 0.12f}, 1.45f, 2.0f, 4, upright(0), true);
        k.rod({-6.9f, 2.95f, 0}, {-6.9f, 2.95f, -0.14f}, 0.10f, 0.07f, 12);
    } else if (named(p, "Tail wing")) {
        wing(k, {0.1f, -5.3f, -5.9f, 0.09f, 1.25f, -5.4f, -5.85f, 0.05f}, 0.1f, 1.25f, 4, flat(side, 1.92f), true);
        wing(k, {1.70f, -5.55f, -5.9f, 0.04f, 2.25f, -5.65f, -5.95f, 0.03f}, 1.70f, 2.25f, 3, upright(side * 1.25f), true);
    } else if (named(p, "Rocket pod")) {
        const glm::vec3 c(0, p.at.y, p.at.z);
        k.spin(c, {{-1.35f, 0.17f}, {-1.25f, 0.21f}, {0.0f, 0.215f}, {0.10f, 0.20f}}, 22);
        std::vector<glm::vec3> front, back;
        for (int i = 0; i < 22; ++i) { const float q = 2 * kPi * f(i) / 22; front.push_back(c + glm::vec3(0.10f, 0.20f * std::cos(q), 0.20f * std::sin(q))); back.push_back(c + glm::vec3(-1.35f, 0.17f * std::cos(q), 0.17f * std::sin(q))); }
        k.cap(front, {1, 0, 0});
        k.cap(back, {-1, 0, 0});
        for (int i = 0; i < 7; ++i) { const float q = 2 * kPi * f(i) / 6, r = i < 6 ? 0.125f : 0; dark.rod(c + glm::vec3(0.0f, r * std::cos(q), r * std::sin(q)), c + glm::vec3(0.108f, r * std::cos(q), r * std::sin(q)), 0.046f, 0.046f, 10); }
        k.block({-0.6f, p.at.y + 0.16f, side * 0.86f}, {0.5f, 0.07f, 0.44f});
    } else if (named(p, "Skid")) {
        k.rod({-1.95f, 0.05f, p.at.z}, {1.45f, 0.05f, p.at.z}, 0.045f, 0.045f, 10);
        k.rod({1.44f, 0.05f, p.at.z}, {1.78f, 0.14f, p.at.z}, 0.045f, 0.045f, 10);
        k.rod({1.77f, 0.135f, p.at.z}, {1.95f, 0.32f, p.at.z}, 0.045f, 0.035f, 10);
    } else if (named(p, "Strut")) k.rod({p.at.x, 0.05f, p.at.z}, {p.at.x, 0.92f, p.at.z * 0.62f}, 0.036f, 0.036f, 8);
}
// ---------------------------------------------------------------- machines on tracks
void tank(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float side = p.at.z < 0 ? -1.0f : 1.0f;
    if (named(p, "Tank")) {
        slab(k, {{-3.15f, 0.78f}, {-2.8f, 0.55f}, {2.75f, 0.55f}, {3.2f, 0.80f}, {3.2f, 1.36f}, {-3.15f, 1.36f}}, 0, 1.03f, 0.05f);
        for (int i = 0; i < 5; ++i) for (float e : {-1.0f, 1.0f}) dark.rod({2.45f - 1.15f * f(i), 0.72f, e * 1.0f}, {2.2f - 1.15f * f(i), 0.52f, e * 1.1f}, 0.10f, 0.08f, 8);      // what the wheels hang on
    } else if (named(p, "Tank nose")) {
        slab(k, {{3.15f, 0.58f}, {3.62f, 1.02f}, {3.15f, 1.38f}}, 0, 1.03f, 0.03f);
        for (float e : {-0.72f, 0.72f}) { dark.rod({3.36f, 0.84f, e}, {3.60f, 0.80f, e}, 0.05f, 0.05f, 8); dark.rod({3.60f, 0.80f, e - 0.10f}, {3.60f, 0.80f, e + 0.10f}, 0.055f, 0.055f, 8); }
    } else if (named(p, "Tank hull")) {
        slab(k, {{-3.22f, 1.36f}, {-3.22f, 1.60f}, {-3.05f, 1.76f}, {1.55f, 1.78f}, {3.42f, 1.36f}}, 0, 1.62f, 0.07f);
        for (float e : {-0.78f, 0.78f}) {                                                         // grilles over the engine
            k.block({-2.42f, 1.785f, e}, {1.06f, 0.05f, 1.16f});
            for (int i = 0; i < 9; ++i) dark.block({-2.86f + 0.11f * f(i), 1.815f, e}, {0.055f, 0.03f, 1.02f});
        }
        k.rod({1.32f, 1.74f, 0.62f}, {1.32f, 1.83f, 0.62f}, 0.31f, 0.28f, 20);                    // the hatch of the driver
        for (float e : {-0.13f, 0.13f}) dark.block({1.62f, 1.80f, 0.62f + e}, {0.10f, 0.10f, 0.20f});
        for (float e : {-1.0f, 1.0f}) {
            dark.rod({2.92f, 1.60f, e * 1.28f}, {3.06f, 1.60f, e * 1.28f}, 0.085f, 0.095f, 14);     // lamps, and a bar that guards them
            for (float d : {-0.17f, 0.17f}) dark.rod({2.90f, 1.46f, e * 1.28f + d}, {3.10f, 1.72f, e * 1.28f + d}, 0.014f, 0.014f, 6);
            dark.rod({3.10f, 1.72f, e * 1.28f - 0.17f}, {3.10f, 1.72f, e * 1.28f + 0.17f}, 0.014f, 0.014f, 6);
            for (int i = 0; i < 9; ++i) { auto rope = [&](int n) { const float t = f(n) / 9; return glm::vec3(glm::mix(-1.3f, 1.35f, t), 1.80f, e * (1.47f + 0.03f * std::sin(t * 9))); }; dark.rod(rope(i), rope(i + 1), 0.022f, 0.022f, 6); }      // tow ropes
        }
        dark.block({2.45f, 1.605f, 0}, {0.05f, 0.05f, 2.2f});                                    // spare links across the slope
    } else if (named(p, "Track guard")) {
        const float z = side * 1.46f;
        slab(k, {{-3.35f, 1.20f}, {-3.42f, 1.34f}, {3.30f, 1.34f}, {3.62f, 1.14f}, {3.58f, 1.10f}, {3.26f, 1.28f}, {-3.20f, 1.28f}}, z, 0.42f, 0.01f);
        for (int i = 0; i < 6; ++i) { const float x = -2.62f + 1.03f * f(i); slab(k, {{x - 0.505f, 1.33f}, {x + 0.505f, 1.33f}, {x + 0.505f, 0.86f}, {x + 0.42f, 0.76f}, {x - 0.42f, 0.76f}, {x - 0.505f, 0.86f}}, side * 1.88f, 0.022f, 0.008f); }      // skirts
        for (float x : {-1.9f, 0.3f}) { slab(k, {{x - 0.55f, 1.36f}, {x - 0.55f, 1.60f}, {x + 0.55f, 1.60f}, {x + 0.55f, 1.36f}}, side * 1.75f, 0.12f, 0.02f); dark.block({x, 1.52f, side * 1.875f}, {0.14f, 0.06f, 0.02f}); }      // boxes for tools
    } else if (named(p, "Exhaust")) { dark.block({-3.24f, 1.05f, 0.6f}, {0.10f, 0.30f, 0.50f}); for (int i = 0; i < 4; ++i) dark.block({-3.31f, 0.95f + 0.07f * f(i), 0.6f}, {0.05f, 0.025f, 0.50f}); }
}

void crane(const VehicleModel::Piece& p, Skin k, Skin dark) {
    const float side = p.at.z < 0 ? -1.0f : 1.0f;
    if (named(p, "Wrecking crane")) {
        slab(k, {{-1.9f, 0.55f}, {1.9f, 0.55f}, {2.1f, 0.75f}, {2.1f, 1.10f}, {1.9f, 1.28f}, {-1.9f, 1.28f}, {-2.1f, 1.10f}, {-2.1f, 0.75f}}, 0, 0.98f, 0.06f);
        for (float x : {-1.35f, 1.35f}) dark.block({x, 0.80f, 0}, {0.45f, 0.36f, 2.35f});           // the axles between the tracks
    } else if (named(p, "Track guard")) {
        slab(k, {{-2.05f, 0.62f}, {2.05f, 0.62f}, {2.35f, 0.86f}, {2.05f, 1.02f}, {-2.05f, 1.02f}, {-2.35f, 0.86f}}, side * 1.30f, 0.17f, 0.03f);      // the beam inside the track
        slab(k, {{-2.45f, 1.10f}, {-2.40f, 1.17f}, {2.40f, 1.17f}, {2.45f, 1.10f}}, side * 1.30f, 0.33f, 0.01f);
        for (float x : {-1.2f, 1.2f}) dark.block({x, 1.176f, side * 1.30f}, {0.9f, 0.014f, 0.46f});       // tread to step on
    } else if (named(p, "Turntable")) {
        k.rod({0, 1.27f, 0}, {0, 1.44f, 0}, 1.02f, 1.02f, 40);
        dark.rod({0, 1.44f, 0}, {0, 1.62f, 0}, 0.94f, 0.94f, 40);
        for (int i = 0; i < 28; ++i) { const float q = 2 * kPi * f(i) / 28; k.rod({0.985f * std::cos(q), 1.43f, 0.985f * std::sin(q)}, {0.985f * std::cos(q), 1.475f, 0.985f * std::sin(q)}, 0.026f, 0.026f, 6); }
    }
}

// The parts that turn. y = 0 is the joint, x points where the gun or the boom does.
void turret(Skin& k, Skin& dark) {
    auto ring = [](float y, float in, float nose) {
        Ring r;
        const std::vector<glm::vec2> half{{1.72f - nose, 0.46f}, {0.92f - nose * 0.6f, 1.30f - in}, {-1.15f, 1.36f - in}, {-1.95f + in * 0.3f, 1.05f - in * 0.7f}};
        for (glm::vec2 h : half) r.push_back({h.x, y, h.y});
        for (size_t i = half.size(); i-- > 0;) r.push_back({half[i].x, y, -half[i].y});
        return r;
    };
    plates(k, {ring(-0.33f, 0.10f, 0.10f), ring(-0.20f, 0, 0), ring(0.34f, 0.34f, 0.46f), ring(0.40f, 0.42f, 0.60f)});
    dark.rod({-0.1f, -0.44f, 0}, {-0.1f, -0.32f, 0}, 1.16f, 1.16f, 32);
    k.rod({-0.45f, 0.38f, 0.42f}, {-0.45f, 0.60f, 0.42f}, 0.42f, 0.39f, 24);                       // the commander's hatch, with glass blocks around it
    k.rod({-0.45f, 0.60f, 0.42f}, {-0.45f, 0.65f, 0.42f}, 0.30f, 0.27f, 20);
    for (int i = 0; i < 8; ++i) { const float q = 2 * kPi * f(i) / 8; dark.block({-0.45f + 0.385f * std::cos(q), 0.53f, 0.42f + 0.385f * std::sin(q)}, {0.12f, 0.07f, 0.12f}); }
    k.rod({-0.5f, 0.38f, -0.45f}, {-0.5f, 0.45f, -0.45f}, 0.33f, 0.30f, 20);
    dark.rod({-0.05f, 0.62f, 0.42f}, {-0.05f, 0.82f, 0.42f}, 0.03f, 0.03f, 6);                     // a machine gun
    dark.block({0.0f, 0.86f, 0.42f}, {0.55f, 0.10f, 0.08f});
    dark.rod({0.25f, 0.87f, 0.42f}, {0.95f, 0.87f, 0.42f}, 0.022f, 0.018f, 8);
    dark.block({0.05f, 0.82f, 0.53f}, {0.22f, 0.16f, 0.12f});
    k.block({0.42f, 0.50f, -0.52f}, {0.42f, 0.24f, 0.36f});                                      // the gunner's sight
    dark.block({0.635f, 0.50f, -0.52f}, {0.02f, 0.16f, 0.28f});
    for (float e : {-1.0f, 1.0f}) for (int i = 0; i < 4; ++i) dark.rod({0.28f - 0.17f * f(i), 0.16f, e * 1.10f}, {0.42f - 0.17f * f(i), 0.30f, e * 1.34f}, 0.055f, 0.055f, 10);      // smoke
    // A basket behind, with a roll and two boxes in it.
    for (float y : {-0.10f, 0.10f, 0.30f}) { dark.rod({-1.8f, y, -1.02f}, {-2.45f, y, -0.95f}, 0.017f, 0.017f, 6); dark.rod({-1.8f, y, 1.02f}, {-2.45f, y, 0.95f}, 0.017f, 0.017f, 6); dark.rod({-2.45f, y, -0.95f}, {-2.45f, y, 0.95f}, 0.017f, 0.017f, 6); }
    for (int i = 0; i < 6; ++i) dark.rod({-2.45f, -0.10f, -0.95f + 0.38f * f(i)}, {-2.45f, 0.30f, -0.95f + 0.38f * f(i)}, 0.014f, 0.014f, 6);
    k.rod({-2.16f, 0.06f, -0.85f}, {-2.16f, 0.06f, 0.05f}, 0.17f, 0.17f, 16);
    k.block({-2.16f, 0.06f, 0.50f}, {0.44f, 0.34f, 0.62f});
}
void gun(Skin& k, Skin& dark) {
    plates(k, {{{0.9f, -0.26f, 0.44f}, {0.9f, 0.32f, 0.40f}, {0.9f, 0.32f, -0.40f}, {0.9f, -0.26f, -0.44f}}, {{1.72f, -0.24f, 0.40f}, {1.60f, 0.25f, 0.34f}, {1.60f, 0.25f, -0.34f}, {1.72f, -0.24f, -0.40f}}, {{1.98f, -0.15f, 0.20f}, {1.94f, 0.15f, 0.18f}, {1.94f, 0.15f, -0.18f}, {1.98f, -0.15f, -0.20f}}});
    k.spin({0, 0, 0}, {{1.8f, 0.150f}, {2.2f, 0.135f}, {3.25f, 0.118f}, {3.26f, 0.125f}, {3.32f, 0.165f}, {3.95f, 0.165f}, {4.02f, 0.120f}, {4.03f, 0.108f}, {5.40f, 0.095f}, {5.42f, 0.115f}, {5.62f, 0.115f}, {5.64f, 0.105f}, {5.64f, 0.070f}}, 24);
    for (float x : {2.55f, 2.95f, 4.45f, 4.95f}) dark.spin({0, 0, 0}, {{x, 0.10f}, {x, 0.128f}, {x + 0.05f, 0.128f}, {x + 0.05f, 0.10f}}, 20);
    dark.spin({0, 0, 0}, {{5.64f, 0.072f}, {5.2f, 0.070f}, {5.2f, 0}}, 18, true);
    dark.rod({1.75f, 0.02f, 0.29f}, {2.12f, 0.02f, 0.29f}, 0.028f, 0.028f, 8);
}
void trackWheel(Skin& k, bool rubber) {                      // one unit across and one wide, turning around x
    if (rubber) { k.spin({0, 0, 0}, {{-0.5f, 0.40f}, {-0.5f, 0.47f}, {-0.42f, 0.5f}, {-0.10f, 0.5f}, {-0.09f, 0.42f}, {0.09f, 0.42f}, {0.10f, 0.5f}, {0.42f, 0.5f}, {0.5f, 0.47f}, {0.5f, 0.40f}}, 32); return; }
    for (float e : {-1.0f, 1.0f}) {
        k.sheet(7, 33, [&](int j, int i) {
            static const glm::vec2 line[7] = {{0.47f, 0.41f}, {0.46f, 0.37f}, {0.30f, 0.33f}, {0.26f, 0.18f}, {0.40f, 0.14f}, {0.50f, 0.11f}, {0.51f, 0.0f}};
            const float q = 2 * kPi * f(i) / 32;
            return glm::vec3(e * line[j].x, line[j].y * std::cos(q), line[j].y * std::sin(q));
        }, [&](glm::vec3 p) { return p - glm::vec3(e, 0, 0); }, true);
        for (int i = 0; i < 8; ++i) { const float q = 2 * kPi * f(i) / 8; const glm::vec3 c(0, 0.255f * std::cos(q), 0.255f * std::sin(q)); k.rod(c + glm::vec3(e * 0.25f, 0, 0), c + glm::vec3(e * 0.36f, 0, 0), 0.026f, 0.022f, 6); }
    }
}
void house(Skin& k, Skin& dark, Skin& glass) {               // what stands on the turntable of the crane; its joint is 1.6 m up
    slab(k, {{-2.35f, 0.04f}, {-2.35f, 1.18f}, {-2.10f, 1.44f}, {0.35f, 1.44f}, {1.15f, 0.85f}, {1.15f, 0.04f}}, 0, 1.06f, 0.05f);
    dark.block({-0.6f, 0.02f, 0}, {3.9f, 0.10f, 2.3f});
    slab(dark, {{-3.10f, 0.12f}, {-3.22f, 0.35f}, {-3.22f, 1.00f}, {-3.02f, 1.24f}, {-2.36f, 1.24f}, {-2.36f, 0.05f}}, 0, 1.24f, 0.10f);       // the counterweight
    for (float e : {-1.0f, 1.0f}) {
        for (float x : {-1.85f, -1.0f}) {                                                         // doors with slots for the air
            k.block({x, 0.72f, e * 1.07f}, {0.78f, 1.04f, 0.03f});
            for (int i = 0; i < 9; ++i) dark.block({x, 0.38f + 0.075f * f(i), e * 1.09f}, {0.60f, 0.030f, 0.015f});
            dark.block({x + 0.31f, 1.10f, e * 1.095f}, {0.04f, 0.14f, 0.03f});
        }
        for (float x : {-2.0f, -0.85f, 0.25f}) k.rod({x, 1.42f, e * 0.98f}, {x, 2.02f, e * 0.98f}, 0.018f, 0.018f, 6);      // the railing on the roof
        for (float y : {1.72f, 2.02f}) k.rod({-2.0f, y, e * 0.98f}, {0.25f, y, e * 0.98f}, 0.018f, 0.018f, 6);
    }
    dark.rod({-1.7f, 1.40f, 0.45f}, {-1.7f, 2.00f, 0.45f}, 0.075f, 0.075f, 14);
    dark.rod({-1.7f, 1.98f, 0.45f}, {-1.86f, 2.16f, 0.45f}, 0.075f, 0.075f, 14);
    dark.block({-0.75f, 1.47f, -0.35f}, {0.9f, 0.08f, 0.8f});
    dark.rod({0.85f, 0.46f, -0.52f}, {0.85f, 0.46f, 0.52f}, 0.14f, 0.14f, 14);                     // the foot of the boom
    // The cab: a frame of posts with glass between them.
    const float z0 = -2.02f, z1 = -1.12f, zm = (z0 + z1) * 0.5f, w = (z1 - z0) * 0.5f;
    slab(k, {{-0.30f, 0.05f}, {-0.30f, 0.72f}, {1.36f, 0.72f}, {1.40f, 0.42f}, {1.20f, 0.05f}}, zm, w, 0.03f);
    slab(k, {{-0.34f, 1.84f}, {-0.28f, 1.94f}, {1.08f, 1.94f}, {1.18f, 1.84f}}, zm, w + 0.03f, 0.03f);
    slab(glass, {{-0.26f, 0.72f}, {-0.26f, 1.85f}, {1.06f, 1.85f}, {1.32f, 0.72f}}, zm, w - 0.02f, 0.01f);
    for (float z : {z0 + 0.03f, z1 - 0.03f}) {
        k.rod({-0.27f, 0.70f, z}, {-0.27f, 1.86f, z}, 0.040f, 0.040f, 8);
        k.rod({1.34f, 0.70f, z}, {1.08f, 1.86f, z}, 0.035f, 0.035f, 8);
        k.rod({0.42f, 0.70f, z}, {0.42f, 1.86f, z}, 0.025f, 0.025f, 8);
    }
    dark.rod({1.36f, 0.80f, zm - 0.1f}, {1.20f, 1.50f, zm + 0.15f}, 0.010f, 0.010f, 5);             // a wiper, a handle, lamps, a step
    dark.rod({0.52f, 0.95f, z0 - 0.02f}, {0.52f, 1.35f, z0 - 0.02f}, 0.014f, 0.014f, 6);
    for (float z : {z0 + 0.15f, z1 - 0.15f}) dark.rod({0.98f, 2.00f, z}, {1.10f, 2.00f, z}, 0.07f, 0.08f, 12);
    dark.block({0.55f, 0.0f, z0 - 0.05f}, {0.7f, 0.04f, 0.25f});
}
void plate(Skin& k) {                                        // a link of a track, the ground is at -y
    k.block({0, 0.15f, 0}, {1.0f, 0.5f, 1.0f});
    k.block({0.18f, -0.25f, 0}, {0.16f, 0.6f, 0.94f});
    k.block({-0.30f, -0.18f, 0}, {0.10f, 0.4f, 0.94f});
    for (float z : {-0.06f, 0.06f}) k.block({0, 0.9f, z}, {0.35f, 1.3f, 0.05f});                    // the horns between the wheels
}
} // namespace

const std::vector<AirMesh>& airMeshes() {
    static const std::vector<AirMesh> all = [] {
        std::vector<AirMesh> out;
        for (int m = 0; m < airPieces(); ++m) {
            const auto [kind, piece] = airPiece(m);
            const auto& p = vehicleModel(kind).pieces[static_cast<size_t>(piece)];
            AirMesh skin, dark;
            Skin a{skin, p.at, p.size}, b{dark, p.at, p.size};
            (kind == VehicleKind::Airliner ? airliner : kind == VehicleKind::Bomber ? bomber : kind == VehicleKind::Stealth ? stealth : kind == VehicleKind::Helicopter ? copter : kind == VehicleKind::Tank ? tank : kind == VehicleKind::Crane ? crane : jet)(p, a, b);
            out.push_back(std::move(skin));
            out.push_back(std::move(dark));
        }
        const size_t first = out.size();
        out.resize(first + static_cast<size_t>(MachinePart::Count));
        auto part = [&](MachinePart q) { return Skin{out[first + static_cast<size_t>(q)], glm::vec3(0), glm::vec3(1)}; };
        Skin a = part(MachinePart::Turret), b = part(MachinePart::TurretDark), c = part(MachinePart::Gun), d = part(MachinePart::GunDark), e = part(MachinePart::Rubber), g = part(MachinePart::Disc), h = part(MachinePart::Plate), i = part(MachinePart::House), j = part(MachinePart::HouseDark), l = part(MachinePart::HouseGlass);
        turret(a, b);
        gun(c, d);
        trackWheel(e, true);
        trackWheel(g, false);
        plate(h);
        house(i, j, l);
        return out;
    }();
    return all;
}
} // namespace fr
