#include "game/outlines.h"
#include <algorithm>
#include <cmath>
#include <map>

namespace fr {
namespace {
constexpr float kJoin = 0.12f;                               // gaps up to twice this wide between parts are closed, metres
constexpr float kTall = 14;                                  // from here on the upper half shows too, if it is slimmer, metres
constexpr float kFlat = 0.5f;                                // paving and kerbs are lower than this

float cross(glm::vec2 a, glm::vec2 b) { return a.x * b.y - a.y * b.x; }

// The corners of a part seen from above, in order round it.
std::vector<glm::vec2> shadowOf(const ObjectDesc& o) {
    std::vector<glm::vec2> all;
    auto add = [&](glm::vec3 p) { const glm::vec3 w = o.at.pos + o.at.rot * p; all.push_back({w.x, w.z}); };
    const glm::vec3 h = o.size * 0.5f;
    if (o.shape == ShapeKind::Cylinder || o.shape == ShapeKind::Barrel || o.shape == ShapeKind::Sphere) {
        const bool ball = o.shape == ShapeKind::Sphere;
        for (int i = 0; i < 12; ++i) {
            const float q = glm::two_pi<float>() * static_cast<float>(i) / 12;
            if (ball) all.push_back(glm::vec2(o.at.pos.x, o.at.pos.z) + h.x * glm::vec2(std::cos(q), std::sin(q)));
            else for (float y : {-h.y, h.y}) add({h.x * std::cos(q), y, h.z * std::sin(q)});
        }
    } else for (int i = 0; i < 8; ++i) add({i & 1 ? h.x : -h.x, i & 2 ? h.y : -h.y, i & 4 ? h.z : -h.z});
    std::sort(all.begin(), all.end(), [](glm::vec2 a, glm::vec2 b) { return a.x != b.x ? a.x < b.x : a.y < b.y; });
    std::vector<glm::vec2> hull;
    for (int side = 0; side < 2; ++side) {
        const size_t from = hull.size();
        for (glm::vec2 p : all) {
            while (hull.size() >= from + 2 && cross(hull.back() - hull[hull.size() - 2], p - hull.back()) <= 1e-5f) hull.pop_back();
            hull.push_back(p);
        }
        hull.pop_back();
        std::reverse(all.begin(), all.end());
    }
    return hull;
}

float topOf(const ObjectDesc& o) {
    const glm::vec3 up = glm::inverse(o.at.rot) * glm::vec3(0, 1, 0);
    return o.at.pos.y + 0.5f * glm::dot(glm::abs(up), o.size);
}

// Finds the corners: leaves out the points that lie on a line between others (Douglas and Peucker).
void thin(const std::vector<glm::vec2>& in, size_t a, size_t b, float off, std::vector<size_t>& out) {
    const glm::vec2 way = in[b] - in[a];
    const float long_ = glm::length(way);
    float worst = off;
    size_t at = 0;
    for (size_t i = a + 1; i < b; ++i) {
        const float far = long_ > 1e-4f ? std::abs(cross(way, in[i] - in[a])) / long_ : glm::distance(in[i], in[a]);
        if (far > worst) { worst = far; at = i; }
    }
    if (!at) { out.push_back(a); return; }
    thin(in, a, at, off, out);
    thin(in, at, b, off, out);
}

// The grid cuts corners off. So every side gets the line through the points in its middle, and the corners are where those lines meet.
std::vector<glm::vec2> sharpen(const std::vector<glm::vec2>& in, const std::vector<size_t>& corner, float step) {
    struct Line { glm::vec2 at, way; };
    const size_t n = corner.size();
    std::vector<Line> side(n);
    for (size_t k = 0; k < n; ++k) {
        const size_t a = corner[k], b = k + 1 < n ? corner[k + 1] : in.size() - 1, off = b - a > 5 ? 2 : 0;
        const glm::vec2 p = in[a + off], q = in[b - off];
        side[k] = {p, q - p};
    }
    std::vector<glm::vec2> out;
    for (size_t k = 0; k < n; ++k) {
        const Line &s = side[(k + n - 1) % n], &t = side[k];
        const glm::vec2 was = in[corner[k]];
        const float turn = cross(s.way, t.way);
        glm::vec2 now = was;
        if (std::abs(turn) > 0.2f * glm::length(s.way) * glm::length(t.way)) now = s.at + s.way * (cross(t.at - s.at, t.way) / turn);
        out.push_back(glm::distance(now, was) < 3 * step ? now : was);
    }
    return out;
}

// How deep each point of a grid lies inside the parts; the outline runs where that is zero.
struct Field {
    glm::vec2 lo{0};
    float step = 1;
    int w = 0, h = 0;
    std::vector<float> deep;
    Field(glm::vec2 from, glm::vec2 to) {
        const glm::vec2 size = to - from;
        step = std::clamp(std::max(size.x, size.y) / 110, 0.3f, 2.0f);
        lo = from - step * 2.0f;
        w = static_cast<int>(size.x / step) + 5;
        h = static_cast<int>(size.y / step) + 5;
        deep.assign(static_cast<size_t>(w * h), -1.0f);
    }
    float& at(int i, int j) { return deep[static_cast<size_t>(j * w + i)]; }
    void add(const std::vector<glm::vec2>& hull) {
        if (hull.size() < 3) return;
        glm::vec2 a(1e9f), b(-1e9f);
        for (glm::vec2 p : hull) { a = glm::min(a, p); b = glm::max(b, p); }
        const glm::ivec2 from = glm::max(glm::ivec2((a - lo) / step) - 1, glm::ivec2(0)), to = glm::min(glm::ivec2((b - lo) / step) + 2, glm::ivec2(w - 1, h - 1));
        for (int j = from.y; j <= to.y; ++j) for (int i = from.x; i <= to.x; ++i) {
            const glm::vec2 p = lo + step * glm::vec2(i, j);
            float& now = at(i, j);
            float d = 1e9f;
            for (size_t k = 0; k < hull.size() && d > now; ++k) {
                const glm::vec2 q = hull[k], e = hull[(k + 1) % hull.size()] - q;
                d = std::min(d, cross(e, p - q) / glm::length(e) + kJoin);
            }
            now = std::max(now, d);
        }
    }
    std::vector<std::vector<glm::vec2>> trace() {
        // Every edge of the grid that the outline crosses leads to the next one.
        std::map<int, std::pair<int, glm::vec2>> next;
        auto edge = [&](int i, int j, int side) { return side == 0 ? (j * w + i) * 2 : side == 1 ? (j * w + i + 1) * 2 + 1 : side == 2 ? ((j + 1) * w + i) * 2 : (j * w + i) * 2 + 1; };
        for (int j = 0; j + 1 < h; ++j) for (int i = 0; i + 1 < w; ++i) {
            const glm::ivec2 c[4]{{i, j}, {i + 1, j}, {i + 1, j + 1}, {i, j + 1}};
            float v[4];
            for (int k = 0; k < 4; ++k) v[k] = at(c[k].x, c[k].y);
            for (int k = 0; k < 4; ++k) {
                if (!(v[k] <= 0 && v[(k + 1) % 4] > 0)) continue;                           // here it comes in, and it leaves on the first side after
                int out = (k + 1) % 4;
                while (!(v[out] > 0 && v[(out + 1) % 4] <= 0)) out = (out + 1) % 4;
                next[edge(i, j, k)] = {edge(i, j, out), lo + step * glm::mix(glm::vec2(c[k]), glm::vec2(c[(k + 1) % 4]), v[k] / (v[k] - v[(k + 1) % 4]))};
            }
        }
        std::vector<std::vector<glm::vec2>> loops;
        while (!next.empty()) {
            std::vector<glm::vec2> all;
            for (auto it = next.begin(); it != next.end();) {
                all.push_back(it->second.second);
                const int to = it->second.first;
                next.erase(it);
                it = next.find(to);
            }
            float area = 0;
            for (size_t i = 0; i < all.size(); ++i) area += cross(all[i], all[(i + 1) % all.size()]) * 0.5f;
            if (std::abs(area) < 1.5f) continue;             // a lamp beside the door, or a chink in the roof
            size_t far = 0;
            for (size_t i = 0; i < all.size(); ++i) if (glm::distance(all[i], all[0]) > glm::distance(all[far], all[0])) far = i;
            all.push_back(all[0]);
            std::vector<size_t> few;
            thin(all, 0, far, 0.35f * step + 0.05f, few);
            thin(all, far, all.size() - 1, 0.35f * step + 0.05f, few);
            if (few.size() > 2) loops.push_back(sharpen(all, few, step));
        }
        return loops;
    }
};

// Cuts the area at the height of every corner. Between two cuts there are only straight sides.
void cutUp(Outline& o) {
    std::vector<float> cuts;
    for (const auto& l : o.loops) for (glm::vec2 p : l) cuts.push_back(p.y);
    std::sort(cuts.begin(), cuts.end());
    for (size_t c = 0; c + 1 < cuts.size(); ++c) {
        const float a = cuts[c], b = cuts[c + 1];
        if (b - a < 1e-4f) continue;
        std::vector<glm::vec2> sides;                        // where each side is at the two cuts
        for (const auto& l : o.loops) for (size_t i = 0; i < l.size(); ++i) {
            const glm::vec2 p = l[i], q = l[(i + 1) % l.size()];
            if (std::min(p.y, q.y) > a || std::max(p.y, q.y) < b) continue;
            auto x = [&](float y) { return p.x + (q.x - p.x) * (y - p.y) / (q.y - p.y); };
            sides.push_back({x(a), x(b)});
        }
        std::sort(sides.begin(), sides.end(), [](glm::vec2 s, glm::vec2 t) { return s.x + s.y < t.x + t.y; });
        for (size_t i = 0; i + 1 < sides.size(); i += 2) o.bands.push_back({glm::vec2(sides[i].x, a), {sides[i + 1].x, a}, {sides[i + 1].y, b}, {sides[i].y, b}});
    }
}
}

bool Outline::has(glm::vec2 p) const {
    bool in = false;
    for (const auto& l : loops) for (size_t i = 0; i < l.size(); ++i) {
        const glm::vec2 a = l[i], b = l[(i + 1) % l.size()];
        if ((a.y > p.y) != (b.y > p.y) && p.x < a.x + (b.x - a.x) * (p.y - a.y) / (b.y - a.y)) in = !in;
    }
    return in;
}

float Outline::area() const {
    float sum = 0;
    for (const auto& b : bands) sum += 0.5f * (b[1].x - b[0].x + b[2].x - b[3].x) * (b[2].y - b[1].y);
    return sum;
}

std::vector<Outline> outlinesOf(const Destruction& d) {
    const auto& sites = d.sites();
    std::vector<Outline> all(sites.size());
    std::vector<std::vector<const ObjectDesc*>> parts(sites.size());
    d.planned([&](int site, const ObjectDesc& o) { if (!sites[static_cast<size_t>(site)].small) parts[static_cast<size_t>(site)].push_back(&o); });
    for (size_t s = 0; s < sites.size(); ++s) {
        if (parts[s].empty()) continue;
        auto draw = [&](Outline& o, float above) {
            Field f(sites[s].lo, sites[s].hi);
            for (const ObjectDesc* p : parts[s]) if (topOf(*p) > above) f.add(shadowOf(*p));
            o.loops = f.trace();
            cutUp(o);
        };
        draw(all[s], kFlat);
        if (all[s].loops.empty()) draw(all[s], -1e9f);       // what is all paving, such as a pier, shows as that
        float top = 0;
        for (const ObjectDesc* p : parts[s]) top = std::max(top, topOf(*p));
        if (top < kTall) continue;
        Outline tower;
        draw(tower, top * 0.45f);
        if (!tower.loops.empty() && tower.area() < 0.9f * all[s].area()) all[s].tower = std::make_shared<Outline>(std::move(tower));
    }
    return all;
}
} // namespace fr
