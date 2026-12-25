// Draws the ground in and around craters: a mesh for each tile of 12 metres with a hole in it, and a picture that says where the old ground is gone.
#include "game/app.h"
#include "render/cells.h"
#include <algorithm>
#include <cmath>

namespace fr {
void App::layPits() {
    std::vector<dig::Hole> now;
    if (show_) now = holesIn(show_->world().objects);
    else now = digging_->pits().holes();
    if (now == pitHoles_) return;
    const bool more = now.size() > pitHoles_.size() && std::equal(pitHoles_.begin(), pitHoles_.end(), now.begin());
    if (!more) {                                             // another world, or further back in a recording
        pits_->clear();
        for (glm::ivec2 t : pitSeen_) renderer_->dug(t * 24, glm::min(glm::ivec2(24), dig::kPicture - t * 24), {});
        pitTiles_.clear();
        pitSeen_.clear();
        pitFloors_.clear();
        pitHoles_.clear();
    }
    std::vector<glm::ivec2> changed;
    for (size_t i = pitHoles_.size(); i < now.size(); ++i) {
        pits_->add(now[i]);
        const auto [a, b] = dig::Pits::tiles(now[i]);
        for (int z = a.y; z <= b.y; ++z) for (int x = a.x; x <= b.x; ++x) if (std::find(changed.begin(), changed.end(), glm::ivec2(x, z)) == changed.end()) changed.push_back({x, z});
    }
    pitHoles_ = std::move(now);
    constexpr int n = dig::kPoints;
    for (glm::ivec2 t : changed) {
        const glm::vec2 lo = dig::Pits::corner(t);
        if (std::find(pitSeen_.begin(), pitSeen_.end(), t) == pitSeen_.end()) pitSeen_.push_back(t);
        const glm::ivec2 from = t * 24, size = glm::min(glm::ivec2(24), dig::kPicture - from);
        std::vector<uint8_t> shares;
        for (int j = 0; j < size.y; ++j) for (int i = 0; i < size.x; ++i) shares.push_back(static_cast<uint8_t>(255 * pits_->share(lo + dig::kFine * (glm::vec2(i, j) + 0.5f)) + 0.5f));
        renderer_->dug(from, size, shares);
        std::vector<uint32_t> ix;
        for (uint32_t j = 0; j + 1 < n; ++j) for (uint32_t i = 0; i + 1 < n; ++i) if (pits_->open(dig::blockOf(lo + dig::kFine * (glm::vec2(i, j) + 0.5f)))) {
            const uint32_t a = j * n + i, c = a + n;
            for (uint32_t v : {a, c, a + 1, a + 1, c, c + 1}) ix.push_back(v);
        }
        if (ix.empty()) continue;
        auto at = std::find(pitTiles_.begin(), pitTiles_.end(), t);
        if (at == pitTiles_.end()) {
            if (pitTiles_.size() >= static_cast<size_t>(dig::kTiles)) continue;
            at = pitTiles_.insert(at, t);
            const float mid = pits_->height(lo + dig::kTile * 0.5f);
            pitFloors_.push_back(mid > -50 ? mid : 0);
        }
        const float floor = pitFloors_[static_cast<size_t>(at - pitTiles_.begin())];
        // One more row on every side, for the slopes at the edges.
        std::vector<float> y(static_cast<size_t>((n + 2) * (n + 2)));
        auto high = [&](int i, int j) -> float& { return y[static_cast<size_t>((j + 1) * (n + 2) + i + 1)]; };
        for (int j = -1; j <= n; ++j) for (int i = -1; i <= n; ++i) high(i, j) = pits_->height(lo + dig::kFine * glm::vec2(i, j));
        std::vector<Vertex> v;
        for (int j = 0; j < n; ++j) for (int i = 0; i < n; ++i) {
            const glm::vec3 slope(high(i - 1, j) - high(i + 1, j), 2 * dig::kFine, high(i, j - 1) - high(i, j + 1));
            v.push_back({glm::vec3(static_cast<float>(i) * dig::kFine - 6, high(i, j) - floor, static_cast<float>(j) * dig::kFine - 6) / dig::kTile, glm::normalize(slope)});
        }
        renderer_->pit(static_cast<int>(at - pitTiles_.begin()), v, ix);
    }
}

void App::drawPits(std::vector<DrawItem>& out) const {
    for (size_t k = 0; k < pitTiles_.size(); ++k) {
        const glm::vec2 mid = dig::Pits::corner(pitTiles_[k]) + dig::kTile * 0.5f;
        DrawItem d;
        d.cell = pitCell(static_cast<int>(k));
        d.pos = {mid.x, pitFloors_[k], mid.y};
        d.size = glm::vec3(dig::kTile);
        d.surface = static_cast<int>(Surface::Dirt);
        d.wear = -2;
        out.push_back(d);
    }
}
} // namespace fr
