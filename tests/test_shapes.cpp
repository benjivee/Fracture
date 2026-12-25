// No two buildings of the world look alike: compared by their outline and roof seen from above, whatever their size and colour.
#include "game/district.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <doctest.h>
#include <string_view>
using namespace fr;

namespace {
constexpr int kSide = 24;
using Relief = std::array<float, kSide * kSide>;            // how high it is, on a grid laid over it, as a share of its full height
Relief reliefOf(const Physics& p, const Destruction& d, int site, float& top) {
    const auto& s = d.sites()[size_t(site)];
    Relief out{};
    top = 0.5f;
    for (int i = 0; i < kSide * kSide; ++i) {
        const glm::vec2 at = s.lo + (s.hi - s.lo) * glm::vec2((float(i % kSide) + 0.5f) / kSide, (float(i / kSide) + 0.5f) / kSide);
        for (const RayHit& hit : p.raycastAll({at.x, 260, at.y}, {0, -1, 0}, 262)) if (d.siteOf(hit.object) == site) { out[size_t(i)] = std::max(0.0f, 260 - hit.distance - 0.3f); break; }
        top = std::max(top, out[size_t(i)]);
    }
    for (float& h : out) h /= top;
    return out;
}
// The smallest difference, however one of them is turned or mirrored.
float apart(const Relief& a, const Relief& b) {
    float best = 1e9f;
    for (int way = 0; way < 8; ++way) {
        float sum = 0;
        for (int z = 0; z < kSide; ++z) for (int x = 0; x < kSide; ++x) {
            int u = way & 1 ? kSide - 1 - x : x, v = way & 2 ? kSide - 1 - z : z;
            if (way & 4) std::swap(u, v);
            sum += std::abs(a[size_t(z * kSide + x)] - b[size_t(v * kSide + u)]);
        }
        best = std::min(best, sum / float(kSide * kSide));
    }
    return best;
}
}

TEST_CASE("no two buildings are alike") {
    Physics p;
    Destruction d{p};
    District k{p, d};
    k.build();
    p.step();                                                // what was just built can be hit from here on
    // What is no building: cranes, bridges, ships and the like come in rows and may look the same.
    static constexpr std::string_view kOther[] = {"crane", "ilo", "tank", "Pylon", "illboard", "Greenhouse", "ridge", "pier", "Train", "Freighter", "Container"};
    struct Look { std::string first; Relief second; float slim; };
    std::vector<Look> all;
    for (size_t i = 0; i < d.sites().size(); ++i) {
        const auto& s = d.sites()[i];
        if (s.small || s.planned < 25 || std::any_of(std::begin(kOther), std::end(kOther), [&](std::string_view w) { return s.name.find(w) != std::string::npos; })) continue;
        float top = 0;
        Relief r = reliefOf(p, d, static_cast<int>(i), top);
        all.push_back({s.name, r, std::log(top / std::sqrt((s.hi.x - s.lo.x) * (s.hi.y - s.lo.y)))});
    }
    float least = 1;
    int alike = 0;
    for (size_t i = 0; i < all.size(); ++i) for (size_t j = 0; j < i; ++j) {
        const float a = apart(all[i].second, all[j].second) + 0.1f * std::abs(all[i].slim - all[j].slim);
        least = std::min(least, a);
        if (a < 0.05f) { ++alike; std::printf("  %s and %s: %.3f\n", all[i].first.c_str(), all[j].first.c_str(), double(a)); }
    }
    std::printf("  %d places compared, the two most alike differ by %.3f\n", int(all.size()), double(least));
    CHECK(alike == 0);
    CHECK(all.size() > 100);
    d.clear();
}
