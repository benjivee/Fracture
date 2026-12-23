#include "structure/frame.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
struct Local { glm::dvec3 d, t; };
// How much a joint is stretched and bent, along its own axes.
Local strain(const FrameJoint& j, glm::dvec3 ra, glm::dvec3 rb, glm::dvec3 sa, glm::dvec3 ta, glm::dvec3 sb, glm::dvec3 tb) {
    const glm::dvec3 d = sb + glm::cross(tb, rb) - sa - glm::cross(ta, ra), t = tb - ta;
    return {{glm::dot(d, j.n), glm::dot(d, j.u), glm::dot(d, j.v)}, {glm::dot(t, j.n), glm::dot(t, j.u), glm::dot(t, j.v)}};
}
bool invert6(double (&a)[6][6], double (&inv)[6][6]) {
    for (int i = 0; i < 6; ++i) for (int j = 0; j < 6; ++j) inv[i][j] = i == j;
    for (int c = 0; c < 6; ++c) {
        int best = c;
        for (int r = c + 1; r < 6; ++r) if (std::abs(a[r][c]) > std::abs(a[best][c])) best = r;
        if (std::abs(a[best][c]) < 1e-12) return false;
        for (int k = 0; k < 6; ++k) { std::swap(a[c][k], a[best][k]); std::swap(inv[c][k], inv[best][k]); }
        const double f = 1 / a[c][c];
        for (int k = 0; k < 6; ++k) { a[c][k] *= f; inv[c][k] *= f; }
        for (int r = 0; r < 6; ++r) {
            if (r == c) continue;
            const double g = a[r][c];
            if (g == 0) continue;
            for (int k = 0; k < 6; ++k) { a[r][k] -= g * a[c][k]; inv[r][k] -= g * inv[c][k]; }
        }
    }
    return true;
}
} // namespace

void Frame::apply(const std::vector<Six>& x, std::vector<Six>& y) const {
    for (Six& s : y) for (double& d : s.v) d = 0;
    auto lin = [&](int i) { const double* v = x[static_cast<size_t>(i)].v; return glm::dvec3(v[0], v[1], v[2]); };
    auto rot = [&](int i) { const double* v = x[static_cast<size_t>(i)].v; return glm::dvec3(v[3], v[4], v[5]); };
    for (const FrameJoint& j : joints) {
        const FrameNode &A = nodes[static_cast<size_t>(j.a)], &B = nodes[static_cast<size_t>(j.b)];
        const glm::dvec3 ra = j.at - A.pos, rb = j.at - B.pos;
        const Local e = strain(j, ra, rb, lin(j.a), rot(j.a), lin(j.b), rot(j.b));
        const glm::dvec3 f = j.n * (e.d.x * j.pull) + j.u * (e.d.y * j.slide) + j.v * (e.d.z * j.slide);
        const glm::dvec3 m = j.n * (e.t.x * j.twist) + j.u * (e.t.y * j.bendU) + j.v * (e.t.z * j.bendV);
        auto add = [&](int i, glm::dvec3 r, double sign) {
            const glm::dvec3 t = glm::cross(r, f) + m;
            double* v = y[static_cast<size_t>(i)].v;
            for (int k = 0; k < 3; ++k) { v[k] += sign * f[k]; v[k + 3] += sign * t[k]; }
        };
        if (!A.fixed) add(j.a, ra, -1);
        if (!B.fixed) add(j.b, rb, 1);
    }
}

void Frame::prepare() {
    const size_t n = nodes.size();
    moves.resize(n);
    inverse_.assign(n * 6, {});
    std::vector<double> block(n * 36, 0.0);
    for (const FrameJoint& j : joints) {
        for (int side = 0; side < 2; ++side) {
            const int i = side ? j.b : j.a;
            const FrameNode& N = nodes[static_cast<size_t>(i)];
            if (N.fixed) continue;
            const glm::dvec3 r = j.at - N.pos;
            double* b = &block[static_cast<size_t>(i) * 36];
            // Each spring direction w adds k * g g^T, where g is how a move of this part stretches it.
            auto spring = [&](glm::dvec3 w, double k, bool turning) {
                double g[6] = {0, 0, 0, 0, 0, 0};
                if (turning) for (int q = 0; q < 3; ++q) g[q + 3] = w[q];
                else {
                    const glm::dvec3 t = glm::cross(r, w);
                    for (int q = 0; q < 3; ++q) { g[q] = w[q]; g[q + 3] = t[q]; }
                }
                for (int p = 0; p < 6; ++p) for (int q = 0; q < 6; ++q) b[p * 6 + q] += k * g[p] * g[q];
            };
            spring(j.n, j.pull, false); spring(j.u, j.slide, false); spring(j.v, j.slide, false);
            spring(j.n, j.twist, true); spring(j.u, j.bendU, true); spring(j.v, j.bendV, true);
        }
    }
    for (size_t i = 0; i < n; ++i) {
        if (nodes[i].fixed) { moves[i] = {}; continue; }
        double a[6][6], inv[6][6];
        for (int p = 0; p < 6; ++p) for (int q = 0; q < 6; ++q) a[p][q] = block[i * 36 + static_cast<size_t>(p * 6 + q)] + (p == q ? 1e-3 : 0);
        if (!invert6(a, inv)) continue;
        for (int p = 0; p < 6; ++p) for (int q = 0; q < 6; ++q) inverse_[i * 6 + static_cast<size_t>(p)].v[q] = inv[p][q];
    }
    started_ = false;
    rounds_ = 0;
}

bool Frame::solve(int maxRounds, double tolerance) {
    const size_t n = nodes.size();
    auto precondition = [&] {
        for (size_t i = 0; i < n; ++i)
            for (size_t p = 0; p < 6; ++p) {
                double s = 0;
                for (int q = 0; q < 6; ++q) s += inverse_[i * 6 + p].v[q] * r_[i].v[q];
                z_[i].v[p] = s;
            }
    };
    auto dot = [&](const std::vector<Six>& a, const std::vector<Six>& b) {
        double s = 0;
        for (size_t i = 0; i < n; ++i) for (int k = 0; k < 6; ++k) s += a[i].v[k] * b[i].v[k];
        return s;
    };
    // Balanced when no part is left with a force error worth more than `tolerance` of the total load.
    auto worst = [&] {
        double w = 0;
        for (const Six& s : r_) w = std::max({w, std::abs(s.v[0]), std::abs(s.v[1]), std::abs(s.v[2]), std::abs(s.v[3]), std::abs(s.v[4]), std::abs(s.v[5])});
        return w;
    };
    if (!started_) {
        r_.assign(n, {}); p_.assign(n, {}); z_.assign(n, {}); ap_.assign(n, {});
        std::vector<Six> x(n);
        double total = 0;
        for (size_t i = 0; i < n; ++i) for (int k = 0; k < 3; ++k) { x[i].v[k] = moves[i].shift[k]; x[i].v[k + 3] = moves[i].turn[k]; }
        apply(x, ap_);
        for (size_t i = 0; i < n; ++i) {
            if (nodes[i].fixed) continue;
            total += glm::length(nodes[i].load);
            for (int k = 0; k < 3; ++k) { r_[i].v[k] = nodes[i].load[k] - ap_[i].v[k]; r_[i].v[k + 3] = -ap_[i].v[k + 3]; }
        }
        target_ = std::max(total, 1.0);
        precondition();
        p_ = z_;
        rz_ = dot(r_, z_);
        started_ = true;
    }
    if (worst() <= tolerance * target_) return true;
    for (int it = 0; it < maxRounds; ++it) {
        apply(p_, ap_);
        const double pap = dot(p_, ap_);
        if (!(pap > 0)) return true;
        const double alpha = rz_ / pap;
        for (size_t i = 0; i < n; ++i)
            for (int k = 0; k < 3; ++k) {
                moves[i].shift[k] += alpha * p_[i].v[k];
                moves[i].turn[k] += alpha * p_[i].v[k + 3];
                r_[i].v[k] -= alpha * ap_[i].v[k];
                r_[i].v[k + 3] -= alpha * ap_[i].v[k + 3];
            }
        ++rounds_;
        if (worst() <= tolerance * target_) return true;
        precondition();
        const double rz = dot(r_, z_), beta = rz / rz_;
        rz_ = rz;
        for (size_t i = 0; i < n; ++i) for (int k = 0; k < 6; ++k) p_[i].v[k] = z_[i].v[k] + beta * p_[i].v[k];
    }
    return false;
}

void Frame::readForces() {
    for (FrameJoint& j : joints) {
        const size_t a = static_cast<size_t>(j.a), b = static_cast<size_t>(j.b);
        const Local e = strain(j, j.at - nodes[a].pos, j.at - nodes[b].pos, moves[a].shift, moves[a].turn, moves[b].shift, moves[b].turn);
        j.force = {e.d.x * j.pull, e.d.y * j.slide, e.d.z * j.slide};
        j.moment = {e.t.x * j.twist, e.t.y * j.bendU, e.t.z * j.bendV};
    }
}

glm::dvec3 Frame::groundReaction() const {
    glm::dvec3 sum(0);
    for (const FrameJoint& j : joints) {
        const bool fa = nodes[static_cast<size_t>(j.a)].fixed, fb = nodes[static_cast<size_t>(j.b)].fixed;
        if (fa == fb) continue;
        const glm::dvec3 f = j.n * j.force.x + j.u * j.force.y + j.v * j.force.z;   // the spring pulls b by -f and a by +f
        sum += fa ? -f : f;
    }
    return sum;
}
} // namespace fr
