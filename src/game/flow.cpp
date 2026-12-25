#include "game/flow.h"
#include <cmath>

namespace fr {
namespace { constexpr float kDry = 0.02f; }

Flow::Flow(glm::vec2 low, float size, int wide, int high, Style s) : lo(low), step(size), w(wide), h(high), style(s) {
    const size_t n = static_cast<size_t>(w * h);
    bed.resize(n, 0);
    deep.resize(n, 0);
    rough.resize(n, 0);
    held.resize(n, 0);
    out_.resize(n, 0);
    u_.resize(static_cast<size_t>((w + 1) * h), 0);
    v_.resize(static_cast<size_t>(w * (h + 1)), 0);
}

void Flow::still() {
    std::fill(u_.begin(), u_.end(), 0.0f);
    std::fill(v_.begin(), v_.end(), 0.0f);
    awake = false;
    speed = 0;
}

double Flow::volume() const { double s = 0; for (float d : deep) s += d; return s * step * step; }

std::vector<uint8_t> Flow::pack() const {
    std::vector<uint8_t> o(deep.size());
    for (size_t i = 0; i < deep.size(); ++i) o[i] = static_cast<uint8_t>(std::clamp(deep[i] * 10 + 0.5f, deep[i] > 0.05f ? 1.0f : 0.0f, 255.0f));
    return o;
}

float Flow::top(glm::vec2 p) const {
    const glm::vec2 q = (p - lo) / step - 0.5f;
    const int i = std::clamp(static_cast<int>(std::floor(q.x)), 0, w - 2), j = std::clamp(static_cast<int>(std::floor(q.y)), 0, h - 2);
    const float a = std::clamp(q.x - static_cast<float>(i), 0.0f, 1.0f), b = std::clamp(q.y - static_cast<float>(j), 0.0f, 1.0f);
    auto s = [&](int x, int y) { const size_t c = cell(x, y); return bed[c] + deep[c]; };
    return glm::mix(glm::mix(s(i, j), s(i + 1, j), a), glm::mix(s(i, j + 1), s(i + 1, j + 1), a), b);
}

void Flow::run(float dt, float gravity) {
    if (!awake) return;
    const float g = gravity * style.pull, k = dt / step;
    un_ = u_;
    vn_ = v_;
    // The new speed over one border, from square a to square b. `ahead` is what the moving mass brings along from the borders around.
    auto border = [&](size_t a, size_t b, float now, float side, float carried) {
        const float ha = deep[a], hb = deep[b];
        if ((ha < kDry && hb < kDry) || held[a] || held[b]) return 0.0f;
        const float sa = bed[a] + ha, sb = bed[b] + hb, high = std::max(bed[a], bed[b]);
        const float thick = std::max(sa, sb) - high;         // how much can cross here
        if (thick < kDry || (sa > sb ? ha : hb) < kDry) return 0.0f;
        float s = now - k * carried;
        s += g * k * std::clamp(sa - sb, -2.5f * step, 2.5f * step);
        const float fast = std::sqrt(s * s + side * side), mean = std::max(0.15f, (ha + hb) * 0.5f);
        const float slow = g * dt * style.grip;              // friction that does not depend on speed
        if (fast <= slow) return 0.0f;
        s *= 1 - slow / fast;
        s /= 1 + dt * gravity * fast * (style.drag + rough[a] + rough[b]) / std::pow(mean, 1.33f);
        return std::clamp(s, -style.fast, style.fast);
    };
    const int W = w + 1;
    speed = 0;
    for (int j = 0; j < h; ++j) for (int i = 1; i < w; ++i) {
        const size_t a = cell(i - 1, j), b = a + 1, f = static_cast<size_t>(j * W + i);
        if (deep[a] < kDry && deep[b] < kDry) { un_[f] = 0; continue; }
        const float now = u_[f], side = (v_[a] + v_[a + static_cast<size_t>(w)] + v_[b] + v_[b + static_cast<size_t>(w)]) * 0.25f, mean = std::max(0.05f, (deep[a] + deep[b]) * 0.5f);
        // What flows in from the squares on both sides and from the rows beside brings its own speed.
        const float qa = std::max(0.0f, (u_[f - 1] + now) * 0.5f) * deep[a], qb = std::min(0.0f, (now + u_[f + 1]) * 0.5f) * deep[b];
        float carried = std::min(qa / mean, 1 / k) * (now - u_[f - 1]) + std::max(qb / mean, -1 / k) * (u_[f + 1] - now);
        if (side > 0 && j > 0) carried += side * (now - u_[f - static_cast<size_t>(W)]);
        if (side < 0 && j + 1 < h) carried += side * (u_[f + static_cast<size_t>(W)] - now);
        un_[f] = border(a, b, now, side, carried);
    }
    for (int j = 1; j < h; ++j) for (int i = 0; i < w; ++i) {
        const size_t b = cell(i, j), a = b - static_cast<size_t>(w), f = b;
        if (deep[a] < kDry && deep[b] < kDry) { vn_[f] = 0; continue; }
        const size_t e = static_cast<size_t>((j - 1) * W + i);
        const float now = v_[f], side = (u_[e] + u_[e + 1] + u_[e + static_cast<size_t>(W)] + u_[e + static_cast<size_t>(W) + 1]) * 0.25f, mean = std::max(0.05f, (deep[a] + deep[b]) * 0.5f);
        const float qa = std::max(0.0f, (v_[f - static_cast<size_t>(w)] + now) * 0.5f) * deep[a], qb = std::min(0.0f, (now + v_[f + static_cast<size_t>(w)]) * 0.5f) * deep[b];
        float carried = std::min(qa / mean, 1 / k) * (now - v_[f - static_cast<size_t>(w)]) + std::max(qb / mean, -1 / k) * (v_[f + static_cast<size_t>(w)] - now);
        if (side > 0 && i > 0) carried += side * (now - v_[f - 1]);
        if (side < 0 && i + 1 < w) carried += side * (v_[f + 1] - now);
        vn_[f] = border(a, b, now, side, carried);
    }
    if (openEnd) for (int i = 0; i < w; ++i) { const size_t c = cell(i, h - 1); vn_[c + static_cast<size_t>(w)] = deep[c] > kDry ? std::max(2.0f, std::sqrt(g * deep[c])) : 0; }
    u_.swap(un_);
    v_.swap(vn_);
    // How much crosses every border. No square gives away more than it has.
    auto across = [&](size_t a, size_t b, float s) {
        const float high = std::max(bed[a], bed[b]);
        return s > 0 ? s * std::clamp(bed[a] + deep[a] - high, 0.0f, deep[a]) : s < 0 ? s * std::clamp(bed[b] + deep[b] - high, 0.0f, deep[b]) : 0.0f;
    };
    std::fill(out_.begin(), out_.end(), 0.0f);
    for (int j = 0; j < h; ++j) for (int i = 1; i < w; ++i) { const size_t b = cell(i, j); float& q = un_[static_cast<size_t>(j * W + i)]; q = across(b - 1, b, u(i, j)); if (q > 0) out_[b - 1] += q; else out_[b] -= q; }
    for (int j = 1; j < h; ++j) for (int i = 0; i < w; ++i) { const size_t b = cell(i, j), a = b - static_cast<size_t>(w); float& q = vn_[b]; q = across(a, b, v(i, j)); if (q > 0) out_[a] += q; else out_[b] -= q; }
    if (openEnd) for (int i = 0; i < w; ++i) { const size_t c = cell(i, h - 1); float& q = vn_[c + static_cast<size_t>(w)]; q = v_[c + static_cast<size_t>(w)] * deep[c]; out_[c] += q; }
    for (size_t c = 0; c < out_.size(); ++c) out_[c] = out_[c] * k > deep[c] ? deep[c] / (out_[c] * k) : 1.0f;        // now: the share that may leave
    auto move = [&](size_t a, size_t b, float q) { const float m = q * k * (q > 0 ? out_[a] : out_[b]); deep[a] -= m; deep[b] += m; };
    for (int j = 0; j < h; ++j) for (int i = 1; i < w; ++i) if (const float q = un_[static_cast<size_t>(j * W + i)]; q != 0) { const size_t b = cell(i, j); move(b - 1, b, q); speed = std::max(speed, std::abs(u(i, j)) * std::min(1.0f, deep[b] * 4)); }
    for (int j = 1; j < h; ++j) for (int i = 0; i < w; ++i) if (const size_t b = cell(i, j); vn_[b] != 0) { move(b - static_cast<size_t>(w), b, vn_[b]); speed = std::max(speed, std::abs(v(i, j)) * std::min(1.0f, deep[b] * 4)); }
    if (openEnd) for (int i = 0; i < w; ++i) { const size_t c = cell(i, h - 1); deep[c] -= vn_[c + static_cast<size_t>(w)] * k * out_[c]; }
    for (float& d : deep) d = std::max(0.0f, d);
}
} // namespace fr
