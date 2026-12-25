#include "render/carbody.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

namespace fr {
namespace {
constexpr float kPi = 3.14159265f, kHalf = kPi * 0.5f;
// Everything below is in metres, with the ground at y = 0, for a car with a body of 4.3 m. Other cars are the same, stretched.
constexpr float kAxle = 1.32f, kAxleY = 0.33f, kArch = 0.395f;
struct Box3 { glm::vec3 at, size; };                          // the boxes these shapes stand for, see garage.cpp
constexpr Box3 kBody{{0, 0.86f, 0}, {4.3f, 0.38f, 1.80f}}, kGlass{{-0.25f, 1.27f, 0}, {2.3f, 0.44f, 1.56f}}, kRoof{{-0.25f, 1.53f, 0}, {2.1f, 0.08f, 1.52f}},
                kLamp{{2.17f, 0.90f, 0}, {0.04f, 0.13f, 1.6f}}, kTail{{-2.17f, 0.90f, 0}, {0.04f, 0.13f, 1.6f}};

float along(const std::vector<glm::vec2>& line, float x) {       // a smooth curve through the points
    size_t i = 0;
    while (i + 2 < line.size() && x > line[i + 1].x) ++i;
    const glm::vec2 a = line[i ? i - 1 : 0], b = line[i], c = line[i + 1], d = line[std::min(i + 2, line.size() - 1)];
    const float h = c.x - b.x, t = std::clamp((x - b.x) / h, 0.0f, 1.0f), m0 = (c.y - a.y) / (c.x - a.x) * h, m1 = (d.y - b.y) / (d.x - b.x) * h, t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * b.y + (t3 - 2 * t2 + t) * m0 + (3 * t2 - 2 * t3) * c.y + (t3 - t2) * m1;
}
float top(float x) {
    static const std::vector<glm::vec2> line{{-2.20f, 0.955f}, {-2.02f, 1.025f}, {-1.55f, 1.055f}, {0.0f, 1.035f}, {0.95f, 1.020f}, {1.45f, 0.965f}, {1.85f, 0.885f}, {2.08f, 0.80f}, {2.20f, 0.715f}};
    return along(line, x);
}
float shoulder(float x) { return top(x) - 0.095f; }
float bump(float x, float at, float wide) { const float t = (x - at) / wide; return std::exp(-t * t); }

// The outline of the car from above: where it is, and which way it faces. `q` runs from the middle of the side (0) to the tip (90 degrees).
struct Rim { glm::vec2 at, out; };
Rim plan(float x, float q, bool nose) {
    const float from = nose ? 1.25f : -1.45f, tip = nose ? 2.165f : -2.165f, n = nose ? 2.9f : 3.6f;
    if (nose ? x <= from : x >= from) return {{x, 0.90f - 0.018f * std::pow(std::abs(x) / 1.4f, 2.0f)}, {0, 1}};
    const float w = 0.90f - 0.016f, a = std::pow(std::max(0.0f, std::sin(q)), 2 / n), b = std::pow(std::max(0.0f, std::cos(q)), 2 / n);
    const glm::vec2 g(std::pow(a, n - 1) / std::abs(tip - from) * (nose ? 1.0f : -1.0f), std::pow(b, n - 1) / w);
    return {{from + (tip - from) * a, w * b}, glm::normalize(g)};
}
// How far the skin stands out from that outline, by height.
float swell(float x, float y, float end) {
    float o = -0.035f * std::pow(std::max(0.0f, y - 0.62f) / 0.4f, 2.0f) - 0.11f * std::pow(std::max(0.0f, 0.44f - y) / 0.22f, 2.0f);
    o += 0.016f * bump(y, 0.845f - 0.03f * x / 2, 0.035f) * (1 - end);                       // the line along the doors
    o -= 0.014f * bump(y, 0.60f, 0.09f) * (1 - end);
    for (float a : {-kAxle, kAxle}) o += 0.022f * std::exp(-std::pow(std::max(0.0f, std::hypot(x - a, y - kAxleY) - kArch) / 0.075f, 2.0f)) * (1 - end);
    o += 0.040f * end * glm::smoothstep(0.63f, 0.58f, y);                                    // bumpers
    return o;
}
struct Station { float x, q, low; bool nose; };
glm::vec3 side(const Station& s, float y, float lift = 0) {
    const Rim r = plan(s.x, s.q, s.nose);
    const float end = glm::smoothstep(0.35f, 0.9f, std::abs(r.out.x));
    const glm::vec2 p = r.at + r.out * (swell(r.at.x, y, end) + lift);
    return {p.x, y, std::max(0.0f, p.y)};
}
float qOf(float x, bool nose) {
    const float from = nose ? 1.25f : -1.45f, tip = nose ? 2.165f : -2.165f, n = nose ? 2.9f : 3.6f, a = std::clamp((x - from) / (tip - from), 0.0f, 1.0f);
    return std::asin(std::pow(a, n / 2));
}

struct Skin {
    std::vector<Vertex>& v;
    std::vector<uint32_t>& ix;
    Box3 box;
    glm::vec3 fit(glm::vec3 p) const { return (p - box.at) / box.size; }
    glm::vec3 face(glm::vec3 n) const { return glm::normalize(n) * box.size; }               // the shader divides by the size again
    // A sheet of rows and columns. Normals come from the neighbours.
    void sheet(int rows, int cols, const std::function<glm::vec3(int, int)>& at, glm::vec3 towards, bool mirror = true) {
        std::vector<glm::vec3> p(static_cast<size_t>(rows * cols));
        auto P = [&](int j, int i) -> glm::vec3& { return p[static_cast<size_t>(std::clamp(j, 0, rows - 1) * cols + std::clamp(i, 0, cols - 1))]; };
        for (int j = 0; j < rows; ++j) for (int i = 0; i < cols; ++i) P(j, i) = at(j, i);
        for (float s : {1.0f, -1.0f}) {
            if (s < 0 && !mirror) break;
            const uint32_t base = static_cast<uint32_t>(v.size());
            for (int j = 0; j < rows; ++j) for (int i = 0; i < cols; ++i) {
                glm::vec3 n(0);
                for (int a : {-1, 1}) for (int b : {-1, 1}) {
                    glm::vec3 u(0), w(0);
                    for (int k = 1; k < 4 && glm::dot(u, u) < 1e-9f; ++k) u = (P(j, i + a * k) - P(j, i)) * static_cast<float>(a);
                    for (int k = 1; k < 4 && glm::dot(w, w) < 1e-9f; ++k) w = (P(j + b * k, i) - P(j, i)) * static_cast<float>(b);
                    const glm::vec3 c = glm::cross(u, w);
                    if (glm::dot(c, c) > 1e-16f) n += glm::normalize(c);
                }
                if (glm::dot(n, n) < 1e-9f) n = towards;
                const glm::vec3 c = P(j, i);
                glm::vec3 to = towards;
                if (towards == glm::vec3(0)) to = {c.x * 0.4f, c.y - 0.9f, c.z};
                if (glm::dot(n, to) < 0) n = -n;
                v.push_back({fit({c.x, c.y, c.z * s}), face({n.x, n.y, n.z * s})});
            }
            for (int j = 0; j + 1 < rows; ++j) for (int i = 0; i + 1 < cols; ++i) {
                const uint32_t a = base + static_cast<uint32_t>(j * cols + i), b = a + 1, c = a + static_cast<uint32_t>(cols), d = c + 1;
                for (auto t : {std::array{a, b, d}, std::array{a, d, c}})
                    if (t[0] != t[1] && glm::length(glm::cross(v[t[1]].pos - v[t[0]].pos, v[t[2]].pos - v[t[0]].pos)) > 1e-9f) ix.insert(ix.end(), t.begin(), t.end());
            }
        }
    }
    void block(glm::vec3 at, glm::vec3 size, float lean = 0) {
        for (int axis = 0; axis < 3; ++axis) for (float s : {-1.0f, 1.0f}) {
            const uint32_t base = static_cast<uint32_t>(v.size());
            glm::vec3 n(0);
            n[axis] = s;
            for (glm::vec2 c : {glm::vec2(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) {
                glm::vec3 p(0);
                p[axis] = s; p[(axis + 1) % 3] = c.x; p[(axis + 2) % 3] = c.y;
                p *= size * 0.5f;
                p.x -= lean * (p.y + size.y * 0.5f);
                v.push_back({fit(at + p), face(n)});
            }
            ix.insert(ix.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
        }
    }
};

std::vector<Station> stations() {
    std::vector<Station> s;
    auto add = [&](float x, float low) { const bool nose = x > 0; s.push_back({x, qOf(x, nose), low, nose}); };
    auto end = [&](bool nose, float from) {                                                   // round to the tip, evenly along the curve
        for (int i = 1; i <= 16; ++i) { const float q = glm::mix(qOf(from, nose), kHalf, static_cast<float>(i) / 16); s.push_back({plan(nose ? 3.0f : -3.0f, q, nose).at.x, q, 0.23f, nose}); }
    };
    auto arch = [&](float a) {
        add(a - kArch, 0.235f);
        for (int i = 0; i <= 16; ++i) { const float t = kPi * (1 - static_cast<float>(i) / 16); add(a + kArch * std::cos(t), kAxleY + kArch * std::sin(t)); }
        add(a + kArch, 0.235f);
    };
    end(false, -kAxle - kArch - 0.02f);
    std::reverse(s.begin(), s.end());
    arch(-kAxle);
    for (int i = 1; i < 10; ++i) add(glm::mix(-kAxle + kArch, kAxle - kArch, static_cast<float>(i) / 10), 0.235f);
    arch(kAxle);
    end(true, kAxle + kArch + 0.02f);
    return s;
}

void body(Skin k) {
    const auto s = stations();
    const int cols = static_cast<int>(s.size());
    auto S = [&](int i) -> const Station& { return s[static_cast<size_t>(i)]; };
    // Sides, all the way round the ends.
    k.sheet(15, cols, [&](int j, int i) { const float hi = shoulder(plan(S(i).x, S(i).q, S(i).nose).at.x), t = static_cast<float>(j) / 14; return side(S(i), glm::mix(S(i).low, hi, t)); }, glm::vec3(0));
    // The bend over the shoulder, bonnet and boot lid.
    k.sheet(10, cols, [&](int j, int i) {
        const glm::vec3 e = side(S(i), shoulder(S(i).x));
        const float a = kHalf * static_cast<float>(j) / 9, c = std::pow(std::max(0.0f, std::cos(a)), 0.42f), h = std::pow(std::sin(a), 0.62f);
        const float crease = 0.010f * bump(e.z * c, 0.52f, 0.06f) * glm::smoothstep(0.95f, 1.3f, S(i).x);
        return glm::vec3(e.x - (S(i).nose ? 0.05f : -0.03f) * h * glm::smoothstep(1.7f, 2.1f, std::abs(e.x)), e.y + 0.095f * h + crease, j == 9 ? 0.0f : e.z * c);
    }, {0, 1, 0});
    // Wheel wells and the floor.
    for (float a : {-kAxle, kAxle}) {
        k.sheet(2, 17, [&](int j, int i) { const float t = kPi * static_cast<float>(i) / 16, x = a + kArch * std::cos(t), y = kAxleY + kArch * std::sin(t); const Station at{x, qOf(x, x > 0), 0, x > 0}; const glm::vec3 p = side(at, y); return glm::vec3(p.x, p.y, j ? 0.56f : p.z); }, {0, -1, 0});
        k.sheet(2, 17, [&](int j, int i) { const float t = kPi * static_cast<float>(i) / 16; return glm::vec3(a + kArch * std::cos(t), j ? kAxleY + kArch * std::sin(t) : 0.24f, 0.56f); }, {0, 0, 1});
    }
    for (auto [a, b] : {std::pair{-2.05f, -kAxle - kArch}, {-kAxle + kArch, kAxle - kArch}, {kAxle + kArch, 2.05f}})
        k.sheet(2, 5, [&, a = a, b = b](int j, int i) { const float x = glm::mix(a, b, static_cast<float>(i) / 4); const Station at{x, qOf(x, x > 0), 0, x > 0}; const glm::vec3 p = side(at, 0.235f); return glm::vec3(p.x, 0.235f, j ? p.z : 0.0f); }, {0, -1, 0});
    // What one sees through the windows.
    for (float z : {-0.37f, 0.37f}) {
        k.block({-0.12f, 1.14f, z}, {0.13f, 0.30f, 0.46f}, 0.25f);
        k.block({-0.17f, 1.345f, z}, {0.09f, 0.13f, 0.25f}, 0.2f);
        k.block({-1.10f, 1.10f, z}, {0.13f, 0.24f, 0.58f}, 0.35f);
    }
    k.block({0.70f, 1.05f, 0}, {0.34f, 0.10f, 1.34f});
    k.block({0.47f, 1.12f, -0.37f}, {0.03f, 0.24f, 0.30f}, -0.45f);
    // Mirrors.
    for (float z : {-0.90f, 0.90f}) { k.block({0.66f, 1.10f, z}, {0.10f, 0.13f, 0.18f}); k.block({0.68f, 1.05f, z * 0.94f}, {0.06f, 0.05f, 0.14f}); }
}

// The windows: an outline at the bottom, a smaller one at the top.
constexpr float kLow = 1.00f, kHigh = 1.485f;
glm::vec3 pane(float q, float h, float lift = 0) {
    const float n = 5.0f, c = std::cos(q), s = std::sin(q), a = std::copysign(std::pow(std::abs(c), 2 / n), c), b = std::copysign(std::pow(std::abs(s), 2 / n), s), full = 0.030f * 4 * h * (1 - h) + lift;
    const float x = glm::mix(-0.33f + 1.33f * a, -0.47f + 0.70f * a, h), z = glm::mix(0.795f, 0.610f, h) * b;
    const glm::vec2 out = glm::normalize(glm::vec2(std::copysign(std::pow(std::abs(a), n - 1), a), std::copysign(std::pow(std::abs(b), n - 1), b)));
    return {x + out.x * full, glm::mix(kLow, kHigh, h), z + out.y * full};
}
float angle(float share) { return std::acos(std::copysign(std::pow(std::abs(share), 2.5f), share)); }      // where along the side: 1 front, -1 back
void glass(Skin k) {
    k.sheet(6, 73, [&](int j, int i) { return pane(2 * kPi * static_cast<float>(i) / 72, static_cast<float>(j) / 5 * 0.96f); }, glm::vec3(0), false);
}
void roof(Skin k) {
    k.sheet(8, 73, [&](int j, int i) {
        const float q = 2 * kPi * static_cast<float>(i) / 72, t = static_cast<float>(j) / 7;
        if (j == 0) return pane(q, 0.915f, 0.010f);
        const glm::vec3 e = pane(q, 1.0f, 0.010f);
        const float a = (j - 1) / 6.0f * kHalf, c = std::pow(std::max(0.0f, std::cos(a)), 0.8f);
        return glm::vec3(-0.47f + (e.x + 0.47f) * c, kHigh + 0.055f * std::pow(std::sin(a), 0.8f) + 0 * t, e.z * c);
    }, {0, 1, 0}, false);
    auto pillar = [&](float from, float to) { k.sheet(7, 5, [&](int j, int i) { const float edge = i == 0 || i == 4 ? -0.004f : 0.011f; return pane(glm::mix(from, to, static_cast<float>(i) / 4), -0.02f + 0.96f * static_cast<float>(j) / 6, edge); }, glm::vec3(0)); };
    pillar(angle(0.965f), angle(0.855f));
    pillar(angle(0.055f), angle(-0.055f));
    pillar(angle(-0.72f), angle(-0.985f));
    // A strip along the foot of the windows.
    k.sheet(2, 73, [&](int j, int i) { return pane(2 * kPi * static_cast<float>(i) / 72, j ? 0.075f : -0.03f, 0.007f); }, glm::vec3(0), false);
}

void lamp(Skin k, bool front) {
    const float q0 = front ? 0.50f : 0.66f, q1 = front ? 1.20f : 1.22f;
    k.sheet(5, 11, [&](int j, int i) {
        const float u = static_cast<float>(i) / 10, q = glm::mix(q0, q1, u);
        const Station s{front ? 3.0f : -3.0f, q, 0, front};
        const float x = plan(s.x, q, front).at.x, hi = shoulder(x) - (front ? 0.005f : 0.03f) + 0.012f, tall = front ? glm::mix(0.10f, 0.15f, std::sin(u * kPi * 0.8f)) : glm::mix(0.13f, 0.16f, u);
        const float t = static_cast<float>(j) / 4, edge = (i == 0 || i == 10 || j == 0 || j == 4) ? -0.004f : 0.010f;
        return side(s, hi - tall * (1 - t), edge);
    }, {front ? 1.0f : -1.0f, 0, 0.4f});
}

// A tyre with rounded shoulders around a rim with five double spokes, the same from both sides.
void wheel(std::vector<Vertex>& v, std::vector<uint32_t>& ix) {
    const glm::vec3 size(0.66f, 0.22f, 0.66f);
    auto put = [&](glm::vec3 p, glm::vec3 n) { v.push_back({p, glm::normalize(n) * size}); };
    const std::vector<glm::vec2> line{{0.0f, 0.10f}, {0.318f, 0.10f}, {0.328f, 0.40f}, {0.338f, 0.455f}, {0.352f, 0.455f}, {0.358f, 0.425f}, {0.385f, 0.485f}, {0.430f, 0.495f}, {0.468f, 0.44f}, {0.492f, 0.34f}, {0.5f, 0.20f}, {0.5f, 0.0f}};
    constexpr int sides = 36;
    for (float s : {1.0f, -1.0f}) {
        for (size_t k = 0; k + 1 < line.size(); ++k) {
            const glm::vec2 a = line[k], b = line[k + 1], d = (b - a) * glm::vec2(size.x, size.y), nn = glm::normalize(glm::vec2(-d.y, d.x));
            const bool hard = k < 5;
            const uint32_t base = static_cast<uint32_t>(v.size());
            auto bend = [&](size_t at) { if (hard || at == 0 || at + 1 >= line.size()) return nn; const glm::vec2 e = (line[at + 1] - line[at - 1]) * glm::vec2(size.x, size.y); return glm::normalize(glm::vec2(-e.y, e.x)); };
            const glm::vec2 na = k == 5 ? nn : bend(k), nb = k + 2 >= line.size() ? glm::vec2(1, 0) : bend(k + 1);
            for (int i = 0; i <= sides; ++i) {
                const float t = 2 * kPi * static_cast<float>(i) / sides, c = std::cos(t), q = std::sin(t);
                put({a.x * c, a.y * s, a.x * q}, {na.x * c, na.y * s, na.x * q});
                put({b.x * c, b.y * s, b.x * q}, {nb.x * c, nb.y * s, nb.x * q});
            }
            for (int i = 0; i < sides; ++i) { const uint32_t e = base + static_cast<uint32_t>(i) * 2; ix.insert(ix.end(), {e, e + 2, e + 1, e + 1, e + 2, e + 3}); }
        }
        auto prism = [&](std::vector<glm::vec2> p, float low, float high) {                  // a flat shape, raised from the disc
            const uint32_t base = static_cast<uint32_t>(v.size());
            for (glm::vec2 c : p) put({c.x, high * s, c.y}, {0, s, 0});
            for (uint32_t i = 1; i + 1 < p.size(); ++i) ix.insert(ix.end(), {base, base + i, base + i + 1});
            glm::vec2 mid(0);
            for (glm::vec2 c : p) mid += c / static_cast<float>(p.size());
            for (size_t i = 0; i < p.size(); ++i) {
                const glm::vec2 a = p[i], b = p[(i + 1) % p.size()], e = b - a;
                glm::vec2 n = glm::normalize(glm::vec2(e.y, -e.x));
                if (glm::dot(n, (a + b) * 0.5f - mid) < 0) n = -n;
                const uint32_t w = static_cast<uint32_t>(v.size());
                for (auto [c, h] : {std::pair{a, low}, {b, low}, {b, high}, {a, high}}) put({c.x, h * s, c.y}, {n.x, 0, n.y});
                ix.insert(ix.end(), {w, w + 1, w + 2, w, w + 2, w + 3});
            }
        };
        for (int i = 0; i < 5; ++i) for (float f : {-1.0f, 1.0f}) {
            const float t = 2 * kPi * static_cast<float>(i) / 5;
            const glm::vec2 out(std::cos(t), std::sin(t)), by(-out.y, out.x);
            auto at = [&](float r, float w) { return out * r + by * w; };
            prism({at(0.05f, f * 0.006f), at(0.05f, f * 0.044f), at(0.324f, f * 0.088f), at(0.330f, f * 0.040f)}, 0.10f, 0.36f);
        }
        std::vector<glm::vec2> hub;
        for (int i = 0; i < 16; ++i) hub.push_back(glm::vec2(std::cos(kPi * static_cast<float>(i) / 8), std::sin(kPi * static_cast<float>(i) / 8)) * 0.075f);
        prism(hub, 0.10f, 0.40f);
    }
}
} // namespace

void carMesh(CarPart part, std::vector<Vertex>& v, std::vector<uint32_t>& ix) {
    switch (part) {
    case CarPart::Body: return body({v, ix, kBody});
    case CarPart::Glass: return glass({v, ix, kGlass});
    case CarPart::Roof: return roof({v, ix, kRoof});
    case CarPart::Lamp: return lamp({v, ix, kLamp}, true);
    case CarPart::TailLamp: return lamp({v, ix, kTail}, false);
    case CarPart::Wheel: return wheel(v, ix);
    case CarPart::None: return;
    }
}
} // namespace fr
