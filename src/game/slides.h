#pragma once
// The lake behind the dam of Red Canyon. When the dam breaks, the water runs down on the town. It pushes what is in its way, and tears at what stands.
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
    float shaking(glm::vec3 at) const;                       // 0 to 1

    Flow lake;
    bool flooding() const { return broken_ && lake.awake; }
    // For whoever draws the surface: goes up whenever it changed.
    int version = 1;
    std::string takeNews() { return std::exchange(news_, {}); }
    std::optional<glm::vec3> loudest(const Flow& f) const;   // the middle of what moves fast
    static constexpr float kRim = 19.2f;                     // of the dam

private:
    struct Drain { float sinks = 0; bool sea = false; };     // metres a second that vanish in the ground
    void fill();
    void lookAtDam();
    void press(Flow& f, std::vector<ObjectId>& near);
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    int dam_ = -1, tick_ = 0, still_ = 0, blow_ = 0;
    bool broken_ = false;
    std::vector<ObjectId> nearLake_;
    std::vector<Drain> drain_;                               // for every square
    std::vector<uint32_t> rock_;                             // per column of squares: what no block covers when the dam is whole. There it meets the cliff
    std::string news_;
    std::mt19937 rng_{23};
};
} // namespace fr
