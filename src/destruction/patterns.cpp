#include "destruction/patterns.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <random>

namespace fr {
namespace {

struct Face { std::vector<glm::dvec3> p; int from; };                  // `from`: the neighbour across it, -1 outside
using Solid = std::vector<Face>;

Solid box(glm::dvec3 h) {
    Solid s;
    for (int a = 0; a < 3; ++a)
        for (double side : {-1.0, 1.0}) {
            Face f{{}, -1};
            const int u = (a + 1) % 3, v = (a + 2) % 3;
            const double su[4] = {-1, 1, 1, -1}, sv[4] = {-1, -1, 1, 1};
            for (int k = 0; k < 4; ++k) {
                const int i = side > 0 ? k : 3 - k;
                glm::dvec3 q;
                q[a] = side * h[a];
                q[u] = su[i] * h[u];
                q[v] = sv[i] * h[v];
                f.p.push_back(q);
            }
            s.push_back(f);
        }
    return s;
}

// Keeps the side of the solid where dot(n, x) <= d, and closes the cut with a new face.
void clip(Solid& s, glm::dvec3 n, double d, int from) {
    std::vector<glm::dvec3> rim;
    Solid out;
    bool cut = false;
    for (Face& f : s) {
        Face g{{}, f.from};
        for (size_t i = 0; i < f.p.size(); ++i) {
            const glm::dvec3 a = f.p[i], b = f.p[(i + 1) % f.p.size()];
            const double da = glm::dot(n, a) - d, db = glm::dot(n, b) - d;
            if (da <= 0) g.p.push_back(a);
            if ((da < 0) != (db < 0) && da != db) {
                const glm::dvec3 c = a + (b - a) * (da / (da - db));
                g.p.push_back(c);
                rim.push_back(c);
                cut = true;
            } 
        }
        if (g.p.size() >= 3) out.push_back(std::move(g));
    }
    if (cut && rim.size() >= 3) {
        glm::dvec3 mid(0);
        for (auto& p : rim) mid += p;
        mid /= static_cast<double>(rim.size());
        const glm::dvec3 u = glm::normalize(std::abs(n.x) < 0.8 ? glm::cross(n, glm::dvec3(1, 0, 0)) : glm::cross(n, glm::dvec3(0, 1, 0))), v = glm::cross(n, u);
        std::sort(rim.begin(), rim.end(), [&](auto& a, auto& b) {
            return std::atan2(glm::dot(a - mid, v), glm::dot(a - mid, u)) < std::atan2(glm::dot(b - mid, v), glm::dot(b - mid, u));
        });
        Face f{{}, from};
        for (auto& p : rim) if (f.p.empty() || glm::distance(p, f.p.back()) > 1e-7) f.p.push_back(p);
        while (f.p.size() > 1 && glm::distance(f.p.front(), f.p.back()) < 1e-7) f.p.pop_back();
        if (f.p.size() >= 3) out.push_back(std::move(f));
    }
    s = std::move(out);
}

std::vector<const Cell*>& allCells() { static std::vector<const Cell*> v; return v; }

// Cuts a box of real proportions around the seed points, then squeezes the result into a 1 m cube.
// `stretch` measures distance unevenly, which makes cells long along an axis with a small value.
Pattern voronoi(glm::dvec3 dims, const std::vector<glm::dvec3>& seeds, glm::dvec3 stretch = glm::dvec3(1)) {
    Pattern out;
    const int n = static_cast<int>(seeds.size());
    std::vector<int> number(seeds.size(), -1);
    for (int i = 0; i < n; ++i) {
        Solid s = box(dims * 0.5);
        for (int j = 0; j < n && !s.empty(); ++j) {
            if (i == j) continue;
            const glm::dvec3 a = seeds[static_cast<size_t>(i)] * stretch, b = seeds[static_cast<size_t>(j)] * stretch;
            glm::dvec3 nn = (b - a) * stretch;
            double d = glm::dot((a + b) * 0.5, b - a);
            const double len = glm::length(nn);
            clip(s, nn / len, d / len, j);
        }
        Cell c;
        std::vector<glm::dvec3> pts;
        double vol = 0;
        glm::dvec3 mid(0);
        for (Face& f : s) {
            std::vector<int> loop;
            for (glm::dvec3 p : f.p) {
                p /= dims;
                int at = -1;
                for (size_t k = 0; k < pts.size(); ++k) if (glm::distance(pts[k], p) < 1e-5) at = static_cast<int>(k);
                if (at < 0) { at = static_cast<int>(pts.size()); pts.push_back(p); }
                if (loop.empty() || (loop.back() != at && loop.front() != at)) loop.push_back(at);
            }
            if (loop.size() < 3) continue;
            for (size_t k = 1; k + 1 < loop.size(); ++k) {
                const glm::dvec3 A = pts[static_cast<size_t>(loop[0])], B = pts[static_cast<size_t>(loop[k])], C = pts[static_cast<size_t>(loop[k + 1])];
                const double v = glm::dot(A, glm::cross(B, C)) / 6;
                vol += v;
                mid += (A + B + C) * 0.25 * v;
            }
            if (f.from >= 0) {
                Cell::Neighbour nb{f.from, {}};
                for (int k : loop) nb.polygon.push_back(glm::vec3(pts[static_cast<size_t>(k)]));
                c.neighbours.push_back(std::move(nb));
            }
            c.faces.push_back(std::move(loop));
        }
        if (vol < 1e-4 || pts.size() < 4) continue;
        mid /= vol;
        c.volume = static_cast<float>(vol);
        c.center = glm::vec3(mid);
        for (auto& p : pts) c.points.push_back(glm::vec3(p - mid));
        number[static_cast<size_t>(i)] = static_cast<int>(out.cells.size());
        out.cells.push_back(std::move(c));
    }
    for (Cell& c : out.cells) {
        for (auto& nb : c.neighbours) nb.cell = number[static_cast<size_t>(nb.cell)];
        std::erase_if(c.neighbours, [](auto& nb) { return nb.cell < 0; });
    }
    return out;
}

struct Library {
    static constexpr int kVariants = 2;
    std::array<Pattern, kVariants> cube, bar, plate, shards, splinters, cracks;
    std::vector<glm::vec3> extents;

    Library() {
        std::mt19937 rng(20261223);
        auto r = [&](double lo, double hi) { return lo + (hi - lo) * (static_cast<double>(rng()) / 4294967296.0); };
        for (int v = 0; v < kVariants; ++v) {
            const size_t i = static_cast<size_t>(v);
            std::vector<glm::dvec3> s;
            for (int k = 0; k < 8; ++k) s.push_back({(k & 1 ? 0.25 : -0.25) + r(-0.2, 0.2), (k & 2 ? 0.25 : -0.25) + r(-0.2, 0.2), (k & 4 ? 0.25 : -0.25) + r(-0.2, 0.2)});
            cube[i] = voronoi({1, 1, 1}, s);
            s.clear();
            for (int k = 0; k < 10; ++k) s.push_back({-3.0 + 6.0 * (k + 0.5) / 10 + r(-0.15, 0.15), r(-0.42, 0.42), r(-0.42, 0.42)});
            bar[i] = voronoi({6, 1, 1}, s);
            s.clear();
            for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) s.push_back({-0.375 + 0.25 * x + r(-0.1, 0.1), -0.375 + 0.25 * y + r(-0.1, 0.1), 0});
            plate[i] = voronoi({1, 1, 0.1}, s);
            s.clear();
            // Glass: rings around the point of impact, so slivers point at it.
            const double cx = r(-0.15, 0.15), cy = r(-0.15, 0.15);
            for (int ring = 0; ring < 3; ++ring) {
                const int count = 6 + ring * 3;
                const double turn = r(0, 6.28);
                for (int k = 0; k < count; ++k) {
                    const double a = turn + 6.2832 * (k + r(-0.25, 0.25)) / count, d = 0.10 + 0.19 * ring + r(-0.03, 0.03);
                    const glm::dvec3 q(cx + std::cos(a) * d, cy + std::sin(a) * d, 0);
                    if (std::abs(q.x) < 0.49 && std::abs(q.y) < 0.49) s.push_back(q);
                }
            }
            shards[i] = voronoi({1, 1, 0.02}, s);
            s.clear();
            for (int k = 0; k < 10; ++k) s.push_back({r(-2.6, 2.6), r(-0.45, 0.45), r(-0.45, 0.45)});
            splinters[i] = voronoi({6, 1, 1}, s, {0.13, 1, 1});
            s.clear();
            for (int k = 0; k < 4; ++k) s.push_back({(k & 1 ? 0.22 : -0.22) + r(-0.2, 0.2), (k & 2 ? 0.22 : -0.22) + r(-0.2, 0.2), r(-0.3, 0.3)});
            cracks[i] = voronoi({1, 1, 1}, s);
        }
        for (auto* set : {&cube, &bar, &plate, &shards, &splinters, &cracks})
            for (Pattern& p : *set)
                for (Cell& c : p.cells) {
                    c.mesh = static_cast<int>(allCells().size());
                    allCells().push_back(&c);
                    glm::vec3 lo(9), hi(-9);
                    for (auto& q : c.points) { lo = glm::min(lo, q); hi = glm::max(hi, q); }
                    extents.push_back(hi - lo);
                }
    }
};
const Library& library() { static const Library l; return l; }

} // namespace

const Cell& cellMesh(int mesh) { library(); return *allCells()[static_cast<size_t>(mesh)]; }
int cellMeshCount() { library(); return static_cast<int>(allCells().size()); }
glm::vec3 cellExtent(int mesh) { return library().extents[static_cast<size_t>(mesh)]; }

Cut chooseCut(MaterialId m, glm::vec3 size, uint32_t seed, bool coarse) {
    const Library& l = library();
    // Order the sides: x longest, z shortest.
    int ax[3] = {0, 1, 2};
    std::sort(ax, ax + 3, [&](int a, int b) { return size[a] > size[b]; });
    glm::mat3 r(0.0f);
    for (int k = 0; k < 3; ++k) r[k][ax[k]] = 1;
    if (glm::determinant(r) < 0) r[2] = -r[2];
    Cut c;
    c.turn = glm::normalize(glm::quat_cast(r));
    c.size = {size[ax[0]], size[ax[1]], size[ax[2]]};
    const bool thin = c.size.z < 0.35f * c.size.y, longish = c.size.x > 2.5f * c.size.y;
    const size_t v = seed % Library::kVariants;
    if (coarse) { c.pattern = &l.cracks[v]; return c; }                        // a piece of a piece
    switch (strength(m).breaks) {
    case Breaks::Splinters: c.pattern = &l.splinters[v]; break;
    case Breaks::Shards: c.pattern = thin ? &l.shards[v] : &l.cube[v]; break;
    case Breaks::Cracks: c.pattern = longish ? &l.bar[v] : &l.cracks[v]; break;
    default: c.pattern = longish ? &l.bar[v] : thin ? &l.plate[v] : &l.cube[v]; break;
    }
    return c;
}
} // namespace fr
