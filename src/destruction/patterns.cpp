#include "destruction/patterns.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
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
            constexpr double kOn = 1e-9;                               // a side already lying on the cut stays as it is
            if (da <= kOn) g.p.push_back(a);
            if ((da <= kOn) != (db <= kOn)) {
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

// The outside of a shape that fills a 1 m cube: it keeps the side where dot(n, x) <= d. No planes: the cube itself.
struct Plane { glm::dvec3 n; double d; };
using Outline = std::vector<Plane>;

Outline ballOutline() {                                                // 62 flat sides, spread evenly
    std::vector<glm::dvec3> v;
    const double g = (1 + std::sqrt(5.0)) / 2;
    for (double a : {-1.0, 1.0}) for (double b : {-g, g}) for (int k = 0; k < 3; ++k) {
        glm::dvec3 q(0);
        q[(k + 1) % 3] = a;
        q[(k + 2) % 3] = b;
        v.push_back(q);                                                // the corners of an icosahedron, 2 m apart
    }
    Outline o;
    auto near = [&](size_t a, size_t b) { return glm::distance(v[a], v[b]) < 2.01; };
    for (size_t a = 0; a < v.size(); ++a) {
        o.push_back({glm::normalize(v[a]), 0.485});
        for (size_t b = a + 1; b < v.size(); ++b) {
            if (!near(a, b)) continue;
            o.push_back({glm::normalize(v[a] + v[b]), 0.485});
            for (size_t c = b + 1; c < v.size(); ++c) if (near(a, c) && near(b, c)) o.push_back({glm::normalize(v[a] + v[b] + v[c]), 0.485});
        }
    }
    return o;
}
Outline roundOutline(int axis) {                                       // a cylinder along x or z
    Outline o;
    constexpr int kSides = 14;
    for (int k = 0; k < kSides; ++k) {
        const double a = 6.283185307 * k / kSides;
        glm::dvec3 n(0);
        n[(axis + 1) % 3] = std::cos(a);
        n[(axis + 2) % 3] = std::sin(a);
        o.push_back({n, 0.4915});
    }
    return o;
}
Outline rockOutline() {
    Outline o;
    std::vector<glm::dvec3> p(rockPoints().begin(), rockPoints().end());
    for (size_t i = 0; i < p.size(); ++i) for (size_t j = i + 1; j < p.size(); ++j) for (size_t k = j + 1; k < p.size(); ++k) {
        glm::dvec3 n = glm::normalize(glm::cross(p[j] - p[i], p[k] - p[i]));
        double lo = 0, hi = 0;
        for (auto& q : p) { const double d = glm::dot(q - p[i], n); lo = std::min(lo, d); hi = std::max(hi, d); }
        if (lo < -1e-5 && hi > 1e-5) continue;                         // cuts through the rock
        if (hi > 1e-5) n = -n;
        const double d = glm::dot(p[i], n);
        if (std::none_of(o.begin(), o.end(), [&](auto& q) { return glm::distance(q.n, n) < 1e-4; })) o.push_back({n, d});
    }
    return o;
}

// Cuts a shape of real proportions around the seed points, then squeezes the result into a 1 m cube.
// `stretch` measures distance unevenly, which makes cells long along an axis with a small value.
Pattern voronoi(glm::dvec3 dims, const std::vector<glm::dvec3>& seeds, glm::dvec3 stretch = glm::dvec3(1), const Outline& outline = {}) {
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
        for (const Plane& q : outline) {
            if (s.empty()) break;
            const glm::dvec3 nn = q.n / dims;
            const double len = glm::length(nn);
            clip(s, nn / len, q.d / len, -1);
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
    using Pair = std::array<Pattern, kVariants>;
    struct Set { Pair cube, bar, plate, shards, splinters, cracks; };  // a shape has only the patterns it can need
    Set box, ball, rod, disc, rock;                                    // a rod is round along x, a disc along z
    std::deque<Pattern> second;                                        // cells of round shapes, broken again
    std::vector<glm::vec3> extents;

    Library() {
        std::mt19937 rng(20261223);
        fill(box, rng, {}, true, true, true);
        fill(ball, rng, ballOutline(), false, false, false);
        fill(rod, rng, roundOutline(0), true, false, false);
        fill(disc, rng, roundOutline(2), false, true, false);
        fill(rock, rng, rockOutline(), false, false, false);
        for (Set* set : {&box, &ball, &rod, &disc, &rock})
            for (Pair* pair : {&set->cube, &set->bar, &set->plate, &set->shards, &set->splinters, &set->cracks})
                for (Pattern& p : *pair) number(p);
        // A box cell is close enough to a box to be cut like one. The rounded ones need cuts of their own.
        for (Set* set : {&ball, &rod, &disc, &rock}) {
            for (Pattern& p : set->cube) breakCells(p, {1, 1, 1}, rng);
            for (Pattern& p : set->bar) breakCells(p, {6, 1, 1}, rng);
            for (Pattern& p : set->plate) breakCells(p, {1, 1, 0.1}, rng);
        }
    }

private:
    static double range(std::mt19937& rng, double lo, double hi) { return lo + (hi - lo) * (static_cast<double>(rng()) / 4294967296.0); }

    void number(Pattern& p) {
        for (Cell& c : p.cells) {
            c.mesh = static_cast<int>(allCells().size());
            allCells().push_back(&c);
            glm::vec3 lo(9), hi(-9);
            for (auto& q : c.points) { lo = glm::min(lo, q); hi = glm::max(hi, q); }
            extents.push_back(hi - lo);
        }
    }

    void breakCells(Pattern& p, glm::dvec3 dims, std::mt19937& rng) {
        for (Cell& c : p.cells) {
            Outline sides;
            for (auto& f : c.faces) {
                const glm::dvec3 a = c.points[static_cast<size_t>(f[0])];
                glm::dvec3 n(0);
                for (size_t k = 1; k + 1 < f.size(); ++k) n += glm::cross(glm::dvec3(c.points[static_cast<size_t>(f[k])]) - a, glm::dvec3(c.points[static_cast<size_t>(f[k + 1])]) - a);
                if (glm::length(n) < 1e-9) continue;
                n = glm::normalize(n);
                sides.push_back({n, glm::dot(n, a)});
            }
            std::vector<glm::dvec3> seeds;
            for (int k = 0; k < 4; ++k) {                              // towards four corners spread round the cell
                const size_t corner = (static_cast<size_t>(k) * c.points.size() / 4 + rng() % 2) % c.points.size();
                seeds.push_back(glm::dvec3(c.points[corner]) * dims * range(rng, 0.35, 0.6));
            }
            second.push_back(voronoi(dims, seeds, glm::dvec3(1), sides));
            number(second.back());
            c.pieces = &second.back();
        }
    }

    static void fill(Set& set, std::mt19937& rng, const Outline& o, bool bars, bool plates, bool glass) {
        auto r = [&](double lo, double hi) { return range(rng, lo, hi); };
        for (int v = 0; v < kVariants; ++v) {
            const size_t i = static_cast<size_t>(v);
            std::vector<glm::dvec3> s;
            for (int k = 0; k < 8; ++k) s.push_back({(k & 1 ? 0.25 : -0.25) + r(-0.2, 0.2), (k & 2 ? 0.25 : -0.25) + r(-0.2, 0.2), (k & 4 ? 0.25 : -0.25) + r(-0.2, 0.2)});
            set.cube[i] = voronoi({1, 1, 1}, s, glm::dvec3(1), o);
            s.clear();
            for (int k = 0; k < 10; ++k) s.push_back({-3.0 + 6.0 * (k + 0.5) / 10 + r(-0.15, 0.15), r(-0.42, 0.42), r(-0.42, 0.42)});
            if (bars) set.bar[i] = voronoi({6, 1, 1}, s, glm::dvec3(1), o);
            s.clear();
            for (int y = 0; y < 4; ++y) for (int x = 0; x < 4; ++x) s.push_back({-0.375 + 0.25 * x + r(-0.1, 0.1), -0.375 + 0.25 * y + r(-0.1, 0.1), 0});
            if (plates) set.plate[i] = voronoi({1, 1, 0.1}, s, glm::dvec3(1), o);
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
            if (glass) set.shards[i] = voronoi({1, 1, 0.02}, s, glm::dvec3(1), o);
            s.clear();
            for (int k = 0; k < 10; ++k) s.push_back({r(-2.6, 2.6), r(-0.45, 0.45), r(-0.45, 0.45)});
            set.splinters[i] = voronoi({6, 1, 1}, s, {0.13, 1, 1}, o);
            s.clear();
            for (int k = 0; k < 4; ++k) s.push_back({(k & 1 ? 0.22 : -0.22) + r(-0.2, 0.2), (k & 2 ? 0.22 : -0.22) + r(-0.2, 0.2), r(-0.3, 0.3)});
            set.cracks[i] = voronoi({1, 1, 1}, s, glm::dvec3(1), o);
        }
    }
};
const Library& library() { static const Library l; return l; }

} // namespace

const Cell& cellMesh(int mesh) { library(); return *allCells()[static_cast<size_t>(mesh)]; }
int cellMeshCount() { library(); return static_cast<int>(allCells().size()); }
glm::vec3 cellExtent(int mesh) { return library().extents[static_cast<size_t>(mesh)]; }

Cut chooseCut(MaterialId m, ShapeKind shape, glm::vec3 size, uint32_t seed, bool coarse) {
    const Library& l = library();
    const bool round = shape == ShapeKind::Cylinder || shape == ShapeKind::Barrel;
    int ax[3] = {0, 1, 2};
    if (round && size.y >= size.x) { ax[0] = 1; ax[1] = 0; }                   // a cylinder stands along its own y
    else if (round) { ax[1] = 2; ax[2] = 1; }
    else if (shape == ShapeKind::Box || shape == ShapeKind::Cell)              // order the sides: x longest, z shortest
        std::sort(ax, ax + 3, [&](int a, int b) { return size[a] > size[b]; });
    glm::mat3 r(0.0f);
    for (int k = 0; k < 3; ++k) r[k][ax[k]] = 1;
    if (glm::determinant(r) < 0) r[2] = -r[2];
    Cut c;
    c.turn = glm::normalize(glm::quat_cast(r));
    c.size = {size[ax[0]], size[ax[1]], size[ax[2]]};
    const Library::Set& set = shape == ShapeKind::Sphere ? l.ball : shape == ShapeKind::Rock ? l.rock : !round ? l.box : ax[0] == 1 ? l.rod : l.disc;
    const bool thin = c.size.z < 0.35f * c.size.y, longish = c.size.x > 2.5f * c.size.y;
    const size_t v = seed % Library::kVariants;
    if (coarse) { c.pattern = &set.cracks[v]; return c; }                      // a piece of a piece
    switch (strength(m).breaks) {
    case Breaks::Splinters: c.pattern = &set.splinters[v]; break;
    case Breaks::Shards: c.pattern = thin ? &set.shards[v] : &set.cube[v]; break;
    case Breaks::Cracks: c.pattern = longish ? &set.bar[v] : &set.cracks[v]; break;
    default: c.pattern = longish ? &set.bar[v] : thin ? &set.plate[v] : &set.cube[v]; break;
    }
    if (c.pattern->cells.empty()) c.pattern = thin && !set.plate[v].cells.empty() ? &set.plate[v] : &set.cube[v];
    return c;
}
} // namespace fr
