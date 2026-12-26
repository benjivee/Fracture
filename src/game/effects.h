#pragma once
// Dust, crumbs and sparks. Only for show: nothing here touches the physics.
#include "destruction/destruction.h"
#include "game/cue.h"
#include "render/renderer.h"

namespace fr {
class Effects {
public:
    int maxDust = 260, maxFlames = 180, maxCrumbs = 220;
    std::vector<Cue>* log = nullptr;                         // everything asked for is noted here, for the replays
    void repeat(const Cue& c);
    void add(const Puff& p);
    void spark(glm::vec3 at);
    void flash(glm::vec3 at, float size);
    void flame(glm::vec3 at, glm::vec3 speed, float size);
    void smoke(glm::vec3 at, glm::vec3 speed, float size, glm::vec4 color, float life);
    void step(float dt, float gravity);
    void collect(std::vector<DrawItem>& items, std::vector<Dust>& dust, glm::vec3 camera) const;
    void clear() { smoke_.clear(); crumbs_.clear(); }

private:
    void burst(glm::vec3 at, float size);
    struct Smoke { glm::vec3 pos, vel; float size, grow, age, life, turn; glm::vec4 color; };
    struct Crumb { glm::vec3 pos, vel; glm::quat rot; glm::vec3 spin; float size, age, life; MaterialId mat; bool hot; };
    float random(float a, float b) { seed_ = seed_ * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed_ >> 8) / 16777216.0f; }
    std::vector<Smoke> smoke_;
    std::vector<Crumb> crumbs_;
    uint32_t seed_ = 5;
};
} // namespace fr
