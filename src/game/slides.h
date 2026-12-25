#pragma once
// The lake behind the dam of Red Canyon and the snow on Frost Peak. When the dam breaks, the water runs down on the town; when a blast shakes
// the snow loose, it comes down on the village. Both push what is in their way, and tear at what stands.
#include "destruction/destruction.h"
#include "game/flow.h"
#include "physics/land.h"

namespace fr {
class Slides {
public:
    Slides(Physics& p, Destruction& d);
    void reset(int dam);                                     // after the world was built
    void step();                                             // one fixed physics step, before the water
    std::string flood();                                     // breaks the dam, and mends it first when there is nothing left to break. Returns what to tell the player
    std::string avalanche();
    void bang(glm::vec3 at, float kilograms);                // an explosion: it may set the snow off
    float shaking(glm::vec3 at) const;                       // 0 to 1

    Flow lake, snow;
    enum class Snow { Waiting, Moving, Lying } state = Snow::Waiting;
    bool flooding() const { return broken_ && lake.awake; }
    // For whoever draws the surface: goes up whenever it changed.
    int version[2] = {1, 1};
    std::string takeNews() { return std::exchange(news_, {}); }
    std::optional<glm::vec3> loudest(const Flow& f) const;   // the middle of what moves fast
    static constexpr float kRim = 19.2f;                     // of the dam

private:
    void lookAtDam();
    void press(Flow& f, std::vector<ObjectId>& near);
    void load();
    void settle();
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    int dam_ = -1, tick_ = 0, still_ = 0, blow_ = 0;
    bool broken_ = false;
    glm::vec2 start_{0};
    float crack_ = 0;                                        // how far the crack in the snow has run
    std::vector<ObjectId> nearLake_, nearSnow_;
    std::vector<uint32_t> rock_;                             // per column of squares: what no block covers when the dam is whole. There it meets the cliff
    ObjectId drift_ = kNoObject;
    std::string news_;
    std::mt19937 rng_{23};
};
} // namespace fr
