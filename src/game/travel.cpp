// Where the map can take the player: free ground at or beside any spot, and the listed places as long as they stand.
#include "game/district.h"
#include "physics/land.h"

namespace fr {
const std::array<District::Area, 11>& District::areas() {
    static const std::array<Area, 11> all{{{"Industrial District", kDistrictLo, kDistrictHi, {0.21f, 0.18f, 0.15f}}, {"Metro City", kCityLo, kCityHi, {0.17f, 0.19f, 0.22f}},
                                          {"Harbor Bay", {96, 94}, {342, kHi.y}, {0.20f, 0.20f, 0.19f}}, {"Green Valley", {96, -290}, {342, -80}, {0.13f, 0.21f, 0.11f}},
                                          {"Military Base", kLo, {36, -290}, {0.25f, 0.19f, 0.12f}}, {"Airport", {342, -290}, {736, -80}, {0.17f, 0.20f, 0.20f}},
                                          {"East City", kEastLo, kEastHi, {0.18f, 0.18f, 0.23f}}, {"Red Canyon", land::kCanyonLo, land::kCanyonHi, {0.26f, 0.16f, 0.10f}},
                                          {"Dust Hills", {land::kSteppeLo.x, land::kSteppeLo.y}, {land::kSteppeHi.x, kDistrictLo.y}, {0.24f, 0.19f, 0.11f}}, {"Sunset Beach", {land::kCoastLo.x, kDistrictHi.y}, {96, 168}, {0.28f, 0.23f, 0.15f}}, {"Fire Mountain", land::kVolcanoLo, land::kVolcanoHi, {0.12f, 0.12f, 0.08f}}}};
    return all;
}

std::optional<glm::vec3> District::groundAt(glm::vec2 p) const {
    constexpr float kSky = 260;
    if (std::none_of(areas().begin(), areas().end(), [&](const Area& a) { return p.x > a.lo.x + 2 && p.x < a.hi.x - 2 && p.y > a.lo.y + 2 && p.y < a.hi.y - 2; })) return std::nullopt;
    float lo = 1e9f, hi = -1e9f;
    for (glm::vec2 o : {glm::vec2(0), {0.5f, 0}, {-0.5f, 0}, {0, 0.5f}, {0, -0.5f}}) {
        const auto hit = physics_.raycast({p.x + o.x, kSky, p.y + o.y}, {0, -1, 0}, kSky + 20);
        if (!hit) return std::nullopt;
        lo = std::min(lo, hit->point.y);
        hi = std::max(hi, hit->point.y);
    }
    const float ground = land::height(p);                    // the hills are not at height 0
    if (lo < ground - 0.8f || hi > ground + (ground != 0 ? 4.0f : 1.3f) || hi - lo > (ground != 0 ? 0.75f : 0.4f)) return std::nullopt;                      // a roof, a wall, the bed of the brook
    if (p.x < land::kCanyonHi.x && p.y > land::kCanyonLo.y && p.y < land::kDam && ground < land::kLake + 0.5f) return std::nullopt;                // the lake
    for (const Water::Pool& w : pools_) if (p.x > w.lo.x && p.x < w.hi.x && p.y > w.lo.y && p.y < w.hi.y && lo < w.level) return std::nullopt;
    return glm::vec3(p.x, hi + 0.1f, p.y);
}

std::optional<District::Place> District::landing(glm::vec2 to, float yaw) const {
    if (const auto here = groundAt(to)) return Place{"", *here, yaw};
    for (float r = 2; r <= 220; r += r < 40 ? 2.0f : 5.0f) {              // far enough to come ashore from the middle of the sea
        const int around = std::max(8, static_cast<int>(r * 2));
        for (int i = 0; i < around; ++i) {
            const float a = 1.5708f - 6.2831853f * static_cast<float>(i) / static_cast<float>(around);       // the south side first: the sun is there
            const glm::vec2 way(std::cos(a), std::sin(a));
            auto spot = groundAt(to + way * r);
            if (!spot) continue;
            for (float back : {9.0f, 6.0f, 3.0f}) if (const auto better = groundAt(to + way * (r + back))) { spot = better; break; }   // a few steps back to see it
            return Place{"", *spot, std::atan2(way.x, way.y), 0.16f};
        }
    }
    return std::nullopt;
}

std::optional<District::Place> District::arrive(const Place& p) const {
    const auto floor = physics_.raycast(p.at + glm::vec3(0, 0.5f, 0), {0, -1, 0}, 2.5f);
    const bool blocked = !physics_.inside(p.at + glm::vec3(0, 1.1f, 0), {0.25f, 0.6f, 0.25f}, {1, 0, 0, 0}, kNoObject).empty();
    if (floor && !blocked) return p;
    auto beside = landing({p.at.x, p.at.z}, p.yaw);
    if (beside) beside->name = p.name;
    return beside;
}
} // namespace fr
