#include "render/body.h"
#include <algorithm>
#include <cmath>
#include <glm/gtc/constants.hpp>

namespace fr {
namespace {
struct Ring { float y, wide, front, back, z = 0, square = 2; };       // half width, half depth to the front (-z) and to the back, shift, 2 = oval, more = boxier

// Rings between the given ones, on a smooth curve, joined into one skin and closed at both ends.
void skin(std::vector<Vertex>& v, std::vector<uint32_t>& ix, const std::vector<Ring>& line, int sides = 28, int between = 5) {
    std::vector<Ring> all;
    const int n = static_cast<int>(line.size());
    auto at = [&](int i) { return line[static_cast<size_t>(std::clamp(i, 0, n - 1))]; };
    for (int i = 0; i + 1 < n; ++i) for (int k = 0; k < between; ++k) {
        const float t = static_cast<float>(k) / static_cast<float>(between);
        auto curve = [&](float Ring::*m) {
            const float a = at(i - 1).*m, b = at(i).*m, c = at(i + 1).*m, d = at(i + 2).*m;
            return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - d + t * (3 * (b - c) + d - a)));
        };
        auto size = [&](float Ring::*m) { return std::max(0.0005f, curve(m)); };
        all.push_back({curve(&Ring::y), size(&Ring::wide), size(&Ring::front), size(&Ring::back), curve(&Ring::z), std::max(1.6f, curve(&Ring::square))});
    }
    all.push_back(line.back());
    const uint32_t base = static_cast<uint32_t>(v.size()), wide = static_cast<uint32_t>(sides + 1);
    for (const Ring& r : all) for (int i = 0; i <= sides; ++i) {
        const float a = glm::two_pi<float>() * static_cast<float>(i) / static_cast<float>(sides), c = std::cos(a), s = std::sin(a), p = 2 / r.square;
        const float x = std::copysign(std::pow(std::abs(c), p), c) * r.wide, z = std::copysign(std::pow(std::abs(s), p), s) * (s < 0 ? r.front : r.back);
        v.push_back({{x, r.y, r.z + z}, glm::vec3(0)});
    }
    const uint32_t rows = static_cast<uint32_t>(all.size());
    const bool up = all.back().y > all.front().y;
    const size_t first = ix.size();
    for (uint32_t j = 0; j + 1 < rows; ++j) for (uint32_t i = 0; i + 1 < wide; ++i) {
        const uint32_t a = base + j * wide + i, b = a + 1, c = a + wide, d = c + 1;
        if (up) ix.insert(ix.end(), {a, c, b, b, c, d}); else ix.insert(ix.end(), {a, b, c, b, d, c});
    }
    for (uint32_t row : {0u, rows - 1}) {                     // the ends
        const Ring& r = all[row];
        const uint32_t mid = static_cast<uint32_t>(v.size());
        v.push_back({{0, r.y, r.z}, glm::vec3(0)});
        for (uint32_t i = 0; i + 1 < wide; ++i) {
            const uint32_t a = base + row * wide + i;
            if ((row == 0) == up) ix.insert(ix.end(), {mid, a, a + 1}); else ix.insert(ix.end(), {mid, a + 1, a});
        }
    }
    for (size_t t = first; t < ix.size(); t += 3) {
        const glm::vec3 n3 = glm::cross(v[ix[t + 1]].pos - v[ix[t]].pos, v[ix[t + 2]].pos - v[ix[t]].pos);
        for (size_t k = 0; k < 3; ++k) v[ix[t + k]].nrm += n3;
    }
    for (uint32_t j = 0; j < rows; ++j) {                     // the seam: first and last point of a ring are the same one
        Vertex &a = v[base + j * wide], &b = v[base + j * wide + wide - 1];
        a.nrm = b.nrm = a.nrm + b.nrm;
    }
    for (size_t i = base; i < v.size(); ++i) v[i].nrm = glm::dot(v[i].nrm, v[i].nrm) > 1e-16f ? glm::normalize(v[i].nrm) : glm::vec3(0, 1, 0);
}
} // namespace

// The player looks along -z. Limbs hang down from their joint at zero.
void bodyMesh(BodyPart part, std::vector<Vertex>& v, std::vector<uint32_t>& ix) {
    switch (part) {
    case BodyPart::Chest:                                    // a hoodie, from its hem at the hips to the collar; zero is the hip joint
        skin(v, ix, {{-0.055f, 0.150f, 0.098f, 0.108f, 0, 2.5f}, {-0.045f, 0.166f, 0.112f, 0.122f, 0, 2.5f}, {0.0f, 0.172f, 0.118f, 0.126f, 0, 2.5f}, {0.10f, 0.170f, 0.116f, 0.112f, 0, 2.4f}, {0.22f, 0.178f, 0.118f, 0.110f, 0, 2.4f},
                     {0.34f, 0.200f, 0.124f, 0.116f, 0, 2.4f}, {0.42f, 0.214f, 0.114f, 0.112f, 0.004f, 2.3f}, {0.472f, 0.208f, 0.094f, 0.098f, 0.008f, 2.2f}, {0.505f, 0.172f, 0.082f, 0.090f, 0.010f, 2.1f}, {0.535f, 0.112f, 0.072f, 0.082f, 0.012f, 2.0f}, {0.556f, 0.068f, 0.058f, 0.066f, 0.010f, 2.0f}}, 36);
        skin(v, ix, {{0.470f, 0.090f, 0.050f, 0.045f, 0.085f, 2.2f}, {0.490f, 0.118f, 0.070f, 0.058f, 0.085f, 2.2f}, {0.530f, 0.112f, 0.075f, 0.058f, 0.072f, 2.1f}, {0.566f, 0.090f, 0.088f, 0.050f, 0.046f, 2.0f}, {0.582f, 0.074f, 0.078f, 0.040f, 0.036f, 2.0f}}, 32);   // the hood, lying on the back
        break;
    case BodyPart::Hips:
        skin(v, ix, {{-0.13f, 0.120f, 0.080f, 0.085f, 0, 2.3f}, {-0.10f, 0.150f, 0.098f, 0.112f, 0, 2.4f}, {-0.03f, 0.160f, 0.104f, 0.120f, 0, 2.4f}, {0.05f, 0.152f, 0.100f, 0.106f, 0, 2.4f}}, 32);
        break;
    case BodyPart::Thigh:
        skin(v, ix, {{0.06f, 0.060f, 0.062f, 0.066f}, {0.035f, 0.080f, 0.082f, 0.088f}, {-0.04f, 0.087f, 0.090f, 0.095f}, {-0.16f, 0.081f, 0.086f, 0.084f}, {-0.30f, 0.068f, 0.073f, 0.069f}, {-0.41f, 0.061f, 0.066f, 0.061f}, {-0.46f, 0.056f, 0.060f, 0.056f}, {-0.485f, 0.038f, 0.042f, 0.040f}});
        break;
    case BodyPart::Shin:                                     // straight jeans, with a turned up hem over the shoe
        skin(v, ix, {{0.05f, 0.040f, 0.044f, 0.040f}, {0.025f, 0.056f, 0.062f, 0.056f}, {-0.03f, 0.060f, 0.064f, 0.062f}, {-0.13f, 0.060f, 0.059f, 0.072f}, {-0.25f, 0.055f, 0.055f, 0.063f}, {-0.36f, 0.053f, 0.057f, 0.058f}, {-0.375f, 0.057f, 0.062f, 0.062f}, {-0.41f, 0.058f, 0.063f, 0.063f}, {-0.415f, 0.052f, 0.056f, 0.056f}});
        break;
    case BodyPart::Shoe:                                     // zero is the ankle; the rings run from the heel to the toes, then the shoe is laid down
    case BodyPart::Sole: {
        const size_t from = v.size();
        const size_t one = ix.size();
        if (part == BodyPart::Shoe) skin(v, ix, {{-0.082f, 0.022f, 0.020f, 0.030f, 0.028f}, {-0.072f, 0.036f, 0.030f, 0.066f, 0.020f}, {-0.03f, 0.044f, 0.040f, 0.082f, 0.012f}, {0.03f, 0.044f, 0.040f, 0.080f, 0.012f}, {0.075f, 0.045f, 0.040f, 0.050f, 0.010f}, {0.13f, 0.049f, 0.040f, 0.024f, 0.006f, 2.2f}, {0.175f, 0.046f, 0.040f, 0.012f, 0.004f, 2.2f}, {0.200f, 0.030f, 0.036f, 0.002f, 0.0f, 2.2f}, {0.206f, 0.016f, 0.028f, 0.0005f, -0.004f}}, 28);
        else skin(v, ix, {{-0.092f, 0.026f, 0.013f, 0.013f, 0, 3.5f}, {-0.084f, 0.040f, 0.015f, 0.015f, 0, 3.5f}, {-0.02f, 0.047f, 0.016f, 0.016f, 0, 3.5f}, {0.06f, 0.047f, 0.016f, 0.016f, 0, 3.5f}, {0.14f, 0.054f, 0.016f, 0.016f, 0, 3.5f}, {0.195f, 0.044f, 0.015f, 0.015f, 0, 3.2f}, {0.215f, 0.024f, 0.012f, 0.012f, 0, 3.0f}}, 24);
        // (x, y, z) -> (x, z, -y): the length runs forward. This turns the skin, it does not mirror it.
        for (size_t i = from; i < v.size(); ++i) { Vertex& q = v[i]; q.pos = {q.pos.x, q.pos.z, -q.pos.y}; q.nrm = {q.nrm.x, q.nrm.z, -q.nrm.y}; }
        (void)one;
        break;
    }
    case BodyPart::Sleeve:                                   // shoulder to elbow
        skin(v, ix, {{0.044f, 0.026f, 0.030f, 0.030f}, {0.030f, 0.046f, 0.052f, 0.052f}, {-0.01f, 0.059f, 0.066f, 0.066f}, {-0.08f, 0.058f, 0.063f, 0.063f}, {-0.18f, 0.053f, 0.056f, 0.056f}, {-0.27f, 0.050f, 0.053f, 0.052f}, {-0.31f, 0.042f, 0.044f, 0.044f}, {-0.325f, 0.024f, 0.026f, 0.026f}});
        break;
    case BodyPart::Arm:                                      // elbow to wrist, with the cuff
        skin(v, ix, {{0.04f, 0.026f, 0.028f, 0.028f}, {0.02f, 0.044f, 0.046f, 0.046f}, {-0.03f, 0.050f, 0.052f, 0.052f}, {-0.12f, 0.047f, 0.048f, 0.048f}, {-0.195f, 0.044f, 0.046f, 0.046f}, {-0.212f, 0.036f, 0.038f, 0.038f}, {-0.245f, 0.035f, 0.037f, 0.037f}, {-0.250f, 0.029f, 0.031f, 0.031f}});
        break;
    case BodyPart::Hand:                                     // half closed, thumb to the front
        skin(v, ix, {{0.02f, 0.021f, 0.026f, 0.026f}, {-0.02f, 0.022f, 0.031f, 0.030f}, {-0.055f, 0.024f, 0.042f, 0.038f, 0, 2.4f}, {-0.090f, 0.023f, 0.042f, 0.038f, 0, 2.4f}, {-0.125f, 0.021f, 0.036f, 0.035f, -0.002f, 2.4f}, {-0.155f, 0.018f, 0.026f, 0.030f, -0.004f, 2.3f}, {-0.166f, 0.008f, 0.012f, 0.014f, -0.004f}}, 22);
        skin(v, ix, {{-0.030f, 0.009f, 0.010f, 0.010f, -0.024f}, {-0.055f, 0.012f, 0.013f, 0.012f, -0.042f}, {-0.085f, 0.011f, 0.011f, 0.011f, -0.052f}, {-0.108f, 0.009f, 0.009f, 0.009f, -0.054f}, {-0.114f, 0.004f, 0.004f, 0.004f, -0.054f}}, 14);
        break;
    case BodyPart::Neck:
        skin(v, ix, {{-0.06f, 0.062f, 0.058f, 0.060f, 0.010f}, {-0.01f, 0.054f, 0.052f, 0.056f, 0.008f}, {0.05f, 0.052f, 0.052f, 0.056f, 0.004f}, {0.09f, 0.054f, 0.054f, 0.058f, 0.0f}}, 24);
        break;
    case BodyPart::Head:                                     // zero is the middle of the head
        skin(v, ix, {{-0.122f, 0.018f, 0.022f, 0.012f, -0.052f}, {-0.114f, 0.036f, 0.040f, 0.030f, -0.044f}, {-0.090f, 0.054f, 0.062f, 0.050f, -0.026f}, {-0.055f, 0.066f, 0.080f, 0.074f, -0.012f}, {-0.010f, 0.073f, 0.086f, 0.092f, -0.004f}, {0.035f, 0.076f, 0.088f, 0.100f, 0}, {0.075f, 0.071f, 0.080f, 0.094f, 0.002f}, {0.105f, 0.054f, 0.058f, 0.070f, 0.006f}, {0.120f, 0.026f, 0.028f, 0.036f, 0.008f}}, 32);
        skin(v, ix, {{0.022f, 0.007f, 0.010f, 0.010f, -0.084f}, {0.000f, 0.009f, 0.018f, 0.012f, -0.084f}, {-0.018f, 0.013f, 0.026f, 0.012f, -0.084f}, {-0.030f, 0.011f, 0.018f, 0.012f, -0.082f}, {-0.034f, 0.005f, 0.008f, 0.008f, -0.082f}}, 14);         // nose
        for (float side : {-1.0f, 1.0f}) {                   // ears
            const size_t from = v.size();
            skin(v, ix, {{-0.034f, 0.004f, 0.006f, 0.006f, 0.004f}, {-0.026f, 0.008f, 0.012f, 0.012f, 0.004f}, {0.0f, 0.010f, 0.017f, 0.017f, 0.008f}, {0.022f, 0.009f, 0.016f, 0.017f, 0.010f}, {0.032f, 0.004f, 0.007f, 0.008f, 0.010f}}, 12, 3);
            for (size_t i = from; i < v.size(); ++i) v[i].pos.x += side * 0.076f;
        }
        break;
    case BodyPart::Hair: {                                   // short, fuller on top, open over the face
        const size_t from = v.size();
        skin(v, ix, {{-0.070f, 0.050f, 0.002f, 0.050f, 0.030f}, {-0.055f, 0.066f, 0.010f, 0.066f, 0.022f}, {-0.010f, 0.079f, 0.014f, 0.088f, 0.012f}, {0.030f, 0.083f, 0.030f, 0.100f, 0.008f}, {0.056f, 0.083f, 0.072f, 0.103f, 0.004f}, {0.070f, 0.082f, 0.094f, 0.103f, 0.002f}, {0.100f, 0.074f, 0.094f, 0.092f, 0.0f}, {0.128f, 0.054f, 0.070f, 0.066f, 0.002f}, {0.142f, 0.026f, 0.034f, 0.034f, 0.004f}}, 36);
        for (size_t i = from; i < v.size(); ++i) {           // locks, combed to one side
            Vertex& q = v[i];
            const float up = glm::smoothstep(0.03f, 0.11f, q.pos.y);
            q.pos += q.nrm * (0.0045f * up * std::sin(q.pos.x * 210 + q.pos.z * 60) + 0.006f * up * glm::smoothstep(0.02f, -0.08f, q.pos.z));
            q.nrm = glm::normalize(q.nrm + glm::vec3(0.35f * up * std::cos(q.pos.x * 210 + q.pos.z * 60), 0, 0));
        }
        break;
    }
    default: break;
    }
}
} // namespace fr
