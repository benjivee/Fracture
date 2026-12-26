#include "render/meshes.h"
#include "render/cells.h"
#include "render/body.h"
#include "render/airframe.h"
#include "render/carbody.h"
#include "destruction/patterns.h"
#include "physics/land.h"
#include "physics/physics.h"
#include <cmath>
#include <functional>
#include <tuple>

namespace fr {
namespace {
constexpr float kPi = 3.14159265f;
struct Builder {
    MeshData out;
    void shape(MeshId id, const std::function<void(std::vector<Vertex>&, std::vector<uint32_t>&)>& f) {
        std::vector<Vertex> v;
        std::vector<uint32_t> ix;
        f(v, ix);
        // Make every triangle face outwards, whatever order it was written in.
        for (size_t t = 0; t < ix.size(); t += 3) {
            const Vertex &a = v[ix[t]], &b = v[ix[t + 1]], &c = v[ix[t + 2]];
            if (glm::dot(glm::cross(b.pos - a.pos, c.pos - a.pos), a.nrm + b.nrm + c.nrm) < 0) std::swap(ix[t + 1], ix[t + 2]);
        }
        out.ranges[static_cast<size_t>(id)] = {static_cast<uint32_t>(out.indices.size()), static_cast<uint32_t>(ix.size()), static_cast<int32_t>(out.vertices.size())};
        out.vertices.insert(out.vertices.end(), v.begin(), v.end());
        out.indices.insert(out.indices.end(), ix.begin(), ix.end());
    }
};

// A box whose corners are little sphere patches. The vertex shader sets the corner size.
void roundedBox(std::vector<Vertex>& v, std::vector<uint32_t>& ix, int steps) {
    const int n = steps * 2;
    for (int axis = 0; axis < 3; ++axis)
        for (float side : {-1.0f, 1.0f}) {
            const uint32_t base = static_cast<uint32_t>(v.size());
            for (int j = 0; j < n; ++j)
                for (int i = 0; i < n; ++i) {
                    auto split = [&](int k, float& sign, float& tilt) {
                        sign = k < steps ? -1.0f : 1.0f;
                        const int m = k < steps ? steps - 1 - k : k - steps;
                        tilt = sign * std::tan(kPi * 0.25f * static_cast<float>(m) / static_cast<float>(steps - 1));
                    };
                    float su, tu, sv, tv;
                    split(i, su, tu);
                    split(j, sv, tv);
                    glm::vec3 p, d;
                    p[axis] = side * 0.5f;
                    p[(axis + 1) % 3] = su * 0.5f;
                    p[(axis + 2) % 3] = sv * 0.5f;
                    d[axis] = side;
                    d[(axis + 1) % 3] = tu;
                    d[(axis + 2) % 3] = tv;
                    v.push_back({p, glm::normalize(d)});
                }
            for (int j = 0; j + 1 < n; ++j)
                for (int i = 0; i + 1 < n; ++i) {
                    const uint32_t a = base + static_cast<uint32_t>(j * n + i), b = a + 1, c = a + static_cast<uint32_t>(n), d = c + 1;
                    // Written in outward order: corners share positions here, so it cannot be worked out later.
                    if (side > 0) ix.insert(ix.end(), {a, b, d, a, d, c});
                    else ix.insert(ix.end(), {a, d, b, a, c, d});
                }
        }
}

// Spins an outline (radius, height) around the vertical axis.
void lathe(std::vector<Vertex>& v, std::vector<uint32_t>& ix, const std::vector<glm::vec2>& line, int sides) {
    for (size_t s = 0; s + 1 < line.size(); ++s) {
        const glm::vec2 a = line[s], b = line[s + 1], d = b - a;
        const glm::vec2 nn = glm::normalize(glm::vec2(d.y, -d.x));
        const uint32_t base = static_cast<uint32_t>(v.size());
        for (int i = 0; i <= sides; ++i) {
            const float t = 2 * kPi * static_cast<float>(i) / static_cast<float>(sides), c = std::cos(t), q = std::sin(t);
            const glm::vec3 nrm(nn.x * c, nn.y, nn.x * q);
            v.push_back({{a.x * c, a.y, a.x * q}, nrm});
            v.push_back({{b.x * c, b.y, b.x * q}, nrm});
        }
        for (int i = 0; i < sides; ++i) {
            const uint32_t k = base + static_cast<uint32_t>(i) * 2;
            if (a.x > 0) ix.insert(ix.end(), {k, k + 2, k + 1});
            if (b.x > 0) ix.insert(ix.end(), {k + 1, k + 2, k + 3});
        }
    }
}
// Crowns of trees: many sheets with leaves on them, in and around the shape that the physics knows. Four corners each, in the order the
// shader expects, and drawn from both sides. The length of the normal says how much light gets to that depth of the crown.
struct Sheets {
    std::vector<Vertex>& v;
    std::vector<uint32_t>& ix;
    uint32_t seed = 9;
    float random(float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; }
    void add(glm::vec3 at, glm::vec3 right, glm::vec3 up, glm::vec3 n, float light) {
        const uint32_t a = static_cast<uint32_t>(v.size());
        for (glm::vec2 c : {glm::vec2(-1, -1), {1, -1}, {1, 1}, {-1, 1}}) v.push_back({at + right * c.x + up * c.y, glm::normalize(n) * light});
        ix.insert(ix.end(), {a, a + 1, a + 2, a, a + 2, a + 3, a, a + 2, a + 1, a, a + 3, a + 2});
    }
    void leafy(int count, float half) {                      // a crown is a heap of smaller ones, with gaps in between
        constexpr int kHeaps = 9;
        glm::vec4 heap[kHeaps];
        for (int k = 0; k < kHeaps; ++k) {
            const float y = k == 0 ? 0.62f : k < 5 ? 0.10f + 0.18f * static_cast<float>(k % 2) : -0.28f + 0.10f * static_cast<float>(k % 3), t = 2.4f * static_cast<float>(k) + 0.5f, r = k == 0 ? 0.10f : k < 5 ? 0.52f : 0.66f;
            heap[k] = glm::vec4(glm::vec3(r * std::cos(t), y, r * std::sin(t)) * 0.5f, k == 0 ? 0.25f : random(0.18f, 0.26f));
        }
        for (int i = 0; i < count; ++i) {
            const glm::vec4 h = heap[i % kHeaps];
            const float n = static_cast<float>(count / kHeaps + 1), y = 1 - 2 * (static_cast<float>(i / kHeaps) + 0.5f) / n, t = 2.3999632f * static_cast<float>(i), r = std::sqrt(std::max(0.0f, 1 - y * y));
            const glm::vec3 out(r * std::cos(t), y, r * std::sin(t)), at = glm::vec3(h) + out * h.w * random(0.62f, 1.0f);
            const glm::vec3 face = glm::normalize(out + glm::vec3(random(-0.8f, 0.8f), random(-0.3f, 0.9f), random(-0.8f, 0.8f)));
            const glm::vec3 side = glm::normalize(glm::cross(face, glm::vec3(random(-1, 1), random(-1, 1), random(-1, 1)))), size = glm::vec3(half * random(0.7f, 1.15f));
            const float open = glm::clamp(0.62f + 0.55f * glm::dot(out, glm::normalize(at + glm::vec3(0, 0.12f, 0))) * glm::length(at) * 2 + 0.22f * out.y, 0.30f, 1.0f);
            add(at, side * size, glm::cross(face, side) * size, out + at * 1.2f + glm::vec3(0, 0.25f, 0), open);
        }
    }
    void needly(int count, float half) {                     // branches that hang down from the stem, longer below
        for (int i = 0; i < count; ++i) {
            const float k = (static_cast<float>(i) + 0.5f) / static_cast<float>(count), t = 2.3999632f * static_cast<float>(i), reach = 0.20f + 0.40f * k, top = 0.50f - 0.78f * k;
            const glm::vec3 out(std::cos(t), 0, std::sin(t)), along = glm::normalize(out * reach + glm::vec3(0, -0.17f - 0.10f * k + random(-0.05f, 0.05f), 0)) * (reach * 0.56f);
            if (i % (count / 6) == 0) add({0, -0.34f + 0.10f * k, 0}, glm::vec3(std::cos(t * 2), 0.12f, std::sin(t * 2)) * 0.34f, glm::vec3(-std::sin(t * 2), 0.05f, std::cos(t * 2)) * 0.34f, {0.2f, -1, 0}, 0.45f);     // no looking up through the middle
            add(out * reach * 0.46f + glm::vec3(0, top - 0.06f, 0), glm::normalize(glm::vec3(-out.z, random(-0.25f, 0.25f), out.x)) * half * (0.55f + 0.6f * k), -along, out + glm::vec3(0, 0.7f, 0), 0.62f + 0.38f * (1 - k * 0.6f));
        }
    }
    void fronds() {                                          // one leaf of a palm: it folds down on both sides and hangs over at its end
        auto low = [](float x, float z) { const float t = z + 0.5f; return 1.5f * t * (1 - t) * 4 - 11.0f * t * t * t - 5.0f * std::abs(x) * (0.4f + t); };
        constexpr int n = 7;
        for (int i = 0; i < n; ++i) for (float s : {-1.0f, 1.0f}) {
            const float a = static_cast<float>(i) / n - 0.5f, b = static_cast<float>(i + 1) / n - 0.5f;
            const uint32_t at = static_cast<uint32_t>(v.size());
            for (glm::vec2 p : {glm::vec2(0, a), {s * 0.9f, a}, {s * 0.9f, b}, {0, b}}) v.push_back({{p.x, low(p.x, p.y), p.y}, glm::normalize(glm::vec3(s * 0.45f, 1, 0.2f)) * 0.95f});
            ix.insert(ix.end(), {at, at + 1, at + 2, at, at + 2, at + 3, at, at + 2, at + 1, at, at + 3, at + 2});
        }
    }
};
} // namespace


MeshData buildMeshes() {
    Builder b;
    b.out.ranges.resize(static_cast<size_t>(static_cast<int>(MeshId::Count) + pitCell(dig::kTiles)));
    // First of all, because the shader tells the corners of a sheet apart by their number.
    for (auto [id, near, count, half] : {std::tuple{MeshId::Leafy, true, 180, 0.150f}, {MeshId::LeafyFar, true, 54, 0.24f}, {MeshId::Needly, false, 46, 0.20f}, {MeshId::NeedlyFar, false, 18, 0.30f}, {MeshId::Fronds, false, 0, 0.0f}}) {
        std::vector<Vertex> v;
        std::vector<uint32_t> ix;
        Sheets s{v, ix};
        if (near) s.leafy(count, half); else if (count) s.needly(count, half); else s.fronds();
        b.out.ranges[static_cast<size_t>(id)] = {static_cast<uint32_t>(b.out.indices.size()), static_cast<uint32_t>(ix.size()), static_cast<int32_t>(b.out.vertices.size())};
        b.out.vertices.insert(b.out.vertices.end(), v.begin(), v.end());
        b.out.indices.insert(b.out.indices.end(), ix.begin(), ix.end());
    }
    b.shape(MeshId::Sphere, [](auto& v, auto& ix) {
        const int rows = 24, cols = 40;
        for (int j = 0; j <= rows; ++j)
            for (int i = 0; i <= cols; ++i) {
                const float t = kPi * static_cast<float>(j) / rows, p = 2 * kPi * static_cast<float>(i) / cols;
                const glm::vec3 n(std::sin(t) * std::cos(p), std::cos(t), std::sin(t) * std::sin(p));
                v.push_back({n * 0.5f, n});
            }
        for (int j = 0; j < rows; ++j)
            for (int i = 0; i < cols; ++i) {
                const uint32_t a = static_cast<uint32_t>(j * (cols + 1) + i), c = a + cols + 1;
                if (j > 0) ix.insert(ix.end(), {a, a + 1, c + 1});
                if (j + 1 < rows) ix.insert(ix.end(), {a, c + 1, c});
            }
    });
    b.shape(MeshId::Cylinder, [](auto& v, auto& ix) {
        lathe(v, ix, {{0, -0.5f}, {0.485f, -0.5f}, {0.5f, -0.49f}, {0.5f, 0.49f}, {0.485f, 0.5f}, {0, 0.5f}}, 40);
    });
    b.shape(MeshId::Barrel, [](auto& v, auto& ix) {
        lathe(v, ix, {{0, -0.475f}, {0.462f, -0.475f}, {0.470f, -0.5f}, {0.492f, -0.5f}, {0.5f, -0.485f}, {0.485f, -0.465f},
                      {0.480f, -0.19f}, {0.5f, -0.175f}, {0.5f, -0.155f}, {0.480f, -0.14f}, {0.480f, 0.14f}, {0.5f, 0.155f},
                      {0.5f, 0.175f}, {0.480f, 0.19f}, {0.485f, 0.465f}, {0.5f, 0.485f}, {0.492f, 0.5f}, {0.470f, 0.5f},
                      {0.462f, 0.475f}, {0, 0.475f}}, 40);
    });
    b.shape(MeshId::Rock, [](auto& v, auto& ix) {
        const auto& p = rockPoints();
        for (size_t i = 0; i < p.size(); ++i)
            for (size_t j = i + 1; j < p.size(); ++j)
                for (size_t k = j + 1; k < p.size(); ++k) {
                    glm::vec3 n = glm::normalize(glm::cross(p[j] - p[i], p[k] - p[i]));
                    int above = 0, below = 0;
                    for (const glm::vec3& q : p) {
                        const float d = glm::dot(q - p[i], n);
                        above += d > 1e-5f;
                        below += d < -1e-5f;
                    }
                    if (above && below) continue;    // not on the outside
                    if (above) n = -n;
                    const uint32_t at = static_cast<uint32_t>(v.size());
                    for (size_t s : {i, j, k}) v.push_back({p[s], n});
                    ix.insert(ix.end(), {at, at + 1, at + 2});
                }
    });
    for (int k = static_cast<int>(CarPart::Body); k <= static_cast<int>(CarPart::Wheel); ++k)
        b.shape(static_cast<MeshId>(static_cast<int>(MeshId::CarBody) + k - 1), [k](auto& v, auto& ix) { carMesh(static_cast<CarPart>(k), v, ix); });
    for (int c = 0; c < cellMeshCount(); ++c)
        b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + c), [c](auto& v, auto& ix) {
            const Cell& k = cellMesh(c);
            for (const auto& face : k.faces) {
                const uint32_t at = static_cast<uint32_t>(v.size());
                const glm::vec3 n = glm::normalize(glm::cross(k.points[static_cast<size_t>(face[1])] - k.points[static_cast<size_t>(face[0])],
                                                              k.points[static_cast<size_t>(face[2])] - k.points[static_cast<size_t>(face[0])]));
                for (int q : face) v.push_back({k.points[static_cast<size_t>(q)], n});
                for (uint32_t i = 1; i + 1 < face.size(); ++i) ix.insert(ix.end(), {at, at + i, at + i + 1});
            }
        });
    for (int k = 0; k < static_cast<int>(BodyPart::Count); ++k)
        b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + cellMeshCount() + k), [k](auto& v, auto& ix) { bodyMesh(static_cast<BodyPart>(k), v, ix); });
    for (size_t k = 0; k < airMeshes().size(); ++k) b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + airCell(static_cast<int>(k))), [k](auto& v, auto& ix) { v = airMeshes()[k].v; ix = airMeshes()[k].ix; });
    const auto& hills = land::pieces();
    for (size_t p = 0; p < hills.size(); ++p)
        b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + landCell(static_cast<int>(p))), [&](auto& v, auto& ix) {
            const land::Piece& h = hills[p];
            for (size_t i = 0; i < h.corners.size(); i += 3) {
                const glm::vec3 n = glm::normalize(glm::cross((h.corners[i + 1] - h.corners[i]) * h.size, (h.corners[i + 2] - h.corners[i]) * h.size)) * h.size;
                for (size_t q = 0; q < 3; ++q) {
                    ix.push_back(static_cast<uint32_t>(v.size()));
                    const glm::vec3 at = h.pos + h.corners[i + q] * h.size;
                    v.push_back({h.corners[i + q], h.which != land::Canyon && h.which != land::Mesa && h.which != land::Rocks && !h.rock ? land::normal({at.x, at.z}) * h.size : glm::normalize(glm::normalize(n / h.size) * 0.45f + land::normal({at.x, at.z}) * 0.55f) * h.size});        // snow is smooth, rock keeps something of its edges
                }
            }
        });
    // The moving water is filled in while the game runs, see Renderer::sheet()
    for (int which : {0, 1, 2}) b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + sheetCell(which)), [which](auto& v, auto& ix) {
        const glm::ivec2 n = sheetSize(which);
        for (int j = 0; j < n.y; ++j) for (int i = 0; i < n.x; ++i) {
            v.push_back({{static_cast<float>(i), 0, static_cast<float>(j)}, {0, 1, 0}});
            const uint32_t a = static_cast<uint32_t>(j * n.x + i), c = a + static_cast<uint32_t>(n.x);
            if (i + 1 < n.x && j + 1 < n.y) ix.insert(ix.end(), {a, c, a + 1, a + 1, c, c + 1});
        }
    });
    // So is the ground in craters, see Renderer::pit()
    for (int slot = 0; slot < dig::kTiles; ++slot) b.shape(static_cast<MeshId>(static_cast<int>(MeshId::Count) + pitCell(slot)), [](auto& v, auto& ix) {
        v.resize(static_cast<size_t>(dig::kPoints * dig::kPoints), {glm::vec3(0), {0, 1, 0}});
        ix.resize(static_cast<size_t>((dig::kPoints - 1) * (dig::kPoints - 1) * 6), 0);
    });
    b.shape(MeshId::FlatBox, [](auto& v, auto& ix) {             // for boxes too far away to see their rounded edges
        for (int axis = 0; axis < 3; ++axis) for (float side : {-0.5f, 0.5f}) {
            const uint32_t at = static_cast<uint32_t>(v.size());
            for (auto [p, q] : {std::pair{-0.5f, -0.5f}, {0.5f, -0.5f}, {0.5f, 0.5f}, {-0.5f, 0.5f}}) {
                Vertex c{glm::vec3(0), glm::vec3(0)};
                c.pos[axis] = side;
                c.pos[(axis + 1) % 3] = p;
                c.pos[(axis + 2) % 3] = q;
                c.nrm[axis] = side * 2;
                v.push_back(c);
            }
            ix.insert(ix.end(), {at, at + 1, at + 2, at, at + 2, at + 3});
        }
    });
    // Added last and directly, because their corner vertices overlap until the shader spreads them.
    for (auto [id, steps] : {std::pair{MeshId::Box, 2}, std::pair{MeshId::SoftBox, 6}}) {
        std::vector<Vertex> v;
        std::vector<uint32_t> ix;
        roundedBox(v, ix, steps);
        b.out.ranges[static_cast<size_t>(id)] = {static_cast<uint32_t>(b.out.indices.size()), static_cast<uint32_t>(ix.size()), static_cast<int32_t>(b.out.vertices.size())};
        b.out.vertices.insert(b.out.vertices.end(), v.begin(), v.end());
        b.out.indices.insert(b.out.indices.end(), ix.begin(), ix.end());
    }
    return b.out;
}
} // namespace fr
