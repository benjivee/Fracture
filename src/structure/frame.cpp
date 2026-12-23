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

// Writes the balance equations: one 6x6 block per part, and one per pair of joined parts.
void Frame::prepare() {
    const size_t n = nodes.size();
    moves.assign(n, {});
    blocks_.clear();
    diagonal_.assign(n, {});
    near_.assign(n, {});
    right_.assign(n, {});
    slot_.assign(n, -1);
    columns_.clear();
    left_.clear();
    links_.assign(n, {});
    for (size_t i = 0; i < n; ++i) {
        if (nodes[i].fixed) continue;
        left_.push_back(static_cast<int>(i));
        for (size_t k = 0; k < 6; ++k) diagonal_[i][k * 7] = 1e-3;             // keeps a part that nothing holds from upsetting the rest
        for (size_t k = 0; k < 3; ++k) right_[i][k] = nodes[i].load[static_cast<int>(k)];
    }
    for (size_t ji = 0; ji < joints.size(); ++ji) {
        const FrameJoint& j = joints[ji];
        const size_t a = static_cast<size_t>(j.a), b = static_cast<size_t>(j.b);
        links_[a].push_back(static_cast<int>(ji));
        links_[b].push_back(static_cast<int>(ji));
        const bool fa = nodes[a].fixed, fb = nodes[b].fixed;
        int pair = -1;
        if (!fa && !fb) {
            for (const Near& e : near_[a]) if (e.node == j.b) pair = e.block;
            if (pair < 0) {
                pair = static_cast<int>(blocks_.size());
                blocks_.push_back({});
                near_[a].push_back({j.b, pair});
                near_[b].push_back({j.a, pair});
            }
        }
        const glm::dvec3 ra = j.at - nodes[a].pos, rb = j.at - nodes[b].pos;
        // Each spring direction w adds k g g^T, where g is how a move of a part stretches it.
        auto spring = [&](glm::dvec3 w, double k, bool turning) {
            double ga[6] = {}, gb[6] = {};
            const glm::dvec3 ta = turning ? w : glm::cross(ra, w), tb = turning ? w : glm::cross(rb, w);
            for (int q = 0; q < 3; ++q) {
                if (!turning) { ga[q] = -w[q]; gb[q] = w[q]; }
                ga[q + 3] = -ta[q];
                gb[q + 3] = tb[q];
            }
            const bool aLow = j.a < j.b;                                        // a pair is stored with the lower number as its rows
            for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) {
                if (!fa) diagonal_[a][r * 6 + c] += k * ga[r] * ga[c];
                if (!fb) diagonal_[b][r * 6 + c] += k * gb[r] * gb[c];
                if (pair >= 0) blocks_[static_cast<size_t>(pair)][r * 6 + c] += k * (aLow ? ga[r] * gb[c] : gb[r] * ga[c]);
            }
        };
        spring(j.n, j.pull, false); spring(j.u, j.slide, false); spring(j.v, j.slide, false);
        spring(j.n, j.twist, true); spring(j.u, j.bendU, true); spring(j.v, j.bendV, true);
    }
    work_ = 0;
    done_ = false;
}

// Takes the parts out of the equations one at a time, always the one with the fewest neighbours. That is exact,
// however badly damaged the structure is. The work can be spread over several calls.
bool Frame::solve(int maxWork) {
    if (done_) return true;
    int spent = 0;
    while (!left_.empty()) {
        if (spent > maxWork) return false;
        size_t pick = 0;
        for (size_t i = 1; i < left_.size(); ++i) if (near_[static_cast<size_t>(left_[i])].size() < near_[static_cast<size_t>(left_[pick])].size()) pick = i;
        const int p = left_[pick];
        left_[pick] = left_.back();
        left_.pop_back();
        const size_t P = static_cast<size_t>(p);
        double d[6][6], inv[6][6];
        for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) d[r][c] = 0.5 * (diagonal_[P][r * 6 + c] + diagonal_[P][c * 6 + r]);
        if (!invert6(d, inv)) for (auto& row : inv) for (double& x : row) x = 0;
        Column col;
        col.node = p;
        for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) col.inverse[r * 6 + c] = inv[r][c];
        const std::vector<Near> around = std::move(near_[P]);
        near_[P].clear();
        std::vector<Block> K(around.size());                                    // rows: neighbour, columns: p
        col.others.resize(around.size());
        for (size_t i = 0; i < around.size(); ++i) {
            const Block& e = blocks_[static_cast<size_t>(around[i].block)];
            Block& w = col.others[i].second;
            col.others[i].first = around[i].node;
            for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) K[i][r * 6 + c] = around[i].node < p ? e[r * 6 + c] : e[c * 6 + r];
            for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) {
                double x = 0;
                for (size_t q = 0; q < 6; ++q) x += K[i][r * 6 + q] * inv[q][c];
                w[r * 6 + c] = x;
            }
            const size_t A = static_cast<size_t>(around[i].node);
            for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) right_[A][r] -= w[r * 6 + c] * right_[P][c];
        }
        for (size_t i = 0; i < around.size(); ++i) {
            const int a = around[i].node;
            const size_t A = static_cast<size_t>(a);
            std::erase_if(near_[A], [&](const Near& e) { return e.node == p; });
            for (const Near& e : near_[A]) slot_[static_cast<size_t>(e.node)] = e.block;
            const Block& w = col.others[i].second;
            for (size_t k = i; k < around.size(); ++k) {
                const int b = around[k].node;
                Block* to = &diagonal_[A];
                if (k != i) {
                    int& s = slot_[static_cast<size_t>(b)];
                    if (s < 0) {
                        const int fresh = static_cast<int>(blocks_.size());
                        blocks_.push_back({});
                        near_[A].push_back({b, fresh});
                        near_[static_cast<size_t>(b)].push_back({a, fresh});
                        s = fresh;
                    }
                    to = &blocks_[static_cast<size_t>(s)];
                }
                Block m;
                for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) {
                    double x = 0;
                    for (size_t q = 0; q < 6; ++q) x += w[r * 6 + q] * K[k][c * 6 + q];
                    m[r * 6 + c] = x;
                }
                if (k == i || a < b) for (size_t q = 0; q < 36; ++q) (*to)[q] -= m[q];
                else for (size_t r = 0; r < 6; ++r) for (size_t c = 0; c < 6; ++c) (*to)[c * 6 + r] -= m[r * 6 + c];
                ++spent;
            }
            for (const Near& e : near_[A]) slot_[static_cast<size_t>(e.node)] = -1;
        }
        spent += 2 + static_cast<int>(left_.size()) / 60;                       // looking for the next one costs a little too
        columns_.push_back(std::move(col));
    }
    for (size_t i = columns_.size(); i-- > 0;) {
        const Column& c = columns_[i];
        const size_t P = static_cast<size_t>(c.node);
        double x[6];
        for (size_t r = 0; r < 6; ++r) {
            x[r] = 0;
            for (size_t q = 0; q < 6; ++q) x[r] += c.inverse[r * 6 + q] * right_[P][q];
        }
        for (const auto& [o, w] : c.others) {
            const Move& m = moves[static_cast<size_t>(o)];
            const double y[6] = {m.shift.x, m.shift.y, m.shift.z, m.turn.x, m.turn.y, m.turn.z};
            for (size_t r = 0; r < 6; ++r) for (size_t q = 0; q < 6; ++q) x[r] -= w[q * 6 + r] * y[q];
        }
        moves[P] = {{x[0], x[1], x[2]}, {x[3], x[4], x[5]}};
    }
    work_ += spent;
    done_ = true;
    return true;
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
