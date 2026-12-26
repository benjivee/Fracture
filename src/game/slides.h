#pragma once
// Water that runs. A tsunami comes in from the sea over Harbor Bay and East City (tsunami.cpp), and
// lava down from Fire Mountain (volcano.cpp).
// The lake behind the dam of Red Canyon. When the dam breaks, the water runs down on the town. It pushes what is in its way, and tears at what stands.
#include "destruction/destruction.h"
#include "game/flow.h"
#include "physics/land.h"

namespace fr {
class Fire;
class Disasters;
class Slides {
public:
    Slides(Physics& p, Destruction& d);
    void reset(int dam);                                     // after the world was built

    // The eruption. `lava` is what is liquid or was poured last, `rock` what became solid before that; both lie on `slope`.
    static constexpr float kBlast = 5, kPours = 62, kCold = 118, kRises = 2.0f;                   // seconds: when it breaks out, when no more lava comes, when all of it is rock; and metres a second in the crater
    Flow lava, slope;
    std::vector<float> rock, heat;                           // heat: 0 cold rock, 1 straight from the mountain
    Fire* fire = nullptr;                                    // set by whoever owns this
    Disasters* sky = nullptr;
    std::string erupt();
    void quiet();                                            // no more lava comes
    bool erupting() const { return fire_ >= 0; }
    float eruptAge() const { return fire_; }
    float hot(glm::vec3 feet) const;                         // above 0: something here stands in lava, this hot
    float rockAt(glm::vec2 p) const;                         // how much rock and lava lies on the old ground
    std::optional<glm::vec3> glowing(glm::vec3 at) const;    // the nearest hot lava, at any time
    std::vector<uint8_t> packLava() const;                   // for recordings and the picture
    std::vector<uint8_t> asleep;                             // the same as it is before any eruption
    glm::vec3 wayOut(glm::vec3 feet) const;                  // the direction in which the lava ends soonest
    int lavaVersion = 1;

    void step();                                             // one fixed physics step, before the water
    std::string flood();                                     // breaks the dam, and mends it first when there is nothing left to break. Returns what to tell the player
    float shaking(glm::vec3 at) const;                       // 0 to 1

    Flow lake;
    bool flooding() const { return broken_ && lake.awake; }

    // The wave: first the sea draws back, then a wall of water comes in, runs through the streets, and drains away.
    static constexpr float kSea = -1.6f, kHigh = 9.0f, kComes = 5, kGone = 16, kOver = 105;     // the level of the sea, how high the wave is out there, and in seconds: when it comes in, when it has, and when all is dry again
    Flow bay;
    std::string surge();                                     // sends one. Returns what to tell the player
    void calm();                                             // no more water comes, and the rest drains quickly
    bool surging() const { return age_ >= 0; }
    float surgeAge() const { return age_; }
    std::optional<glm::vec3> roaring(glm::vec3 at) const;    // the nearest fast water of the wave
    // For whoever draws the surface: goes up whenever it changed.
    int version = 1, bayVersion = 1;
    std::string takeNews() { return std::exchange(news_, {}); }
    std::optional<glm::vec3> loudest(const Flow& f) const;   // the middle of what moves fast
    static constexpr float kRim = 19.2f;                     // of the dam

private:
    struct Drain { float sinks = 0; bool sea = false; };     // metres a second that vanish in the ground
    void fill();
    void lookAtDam();
    void mountain();
    void cold();
    void burn();                                             // one step of the eruption
    void scorch();
    void harden();
    void shore();                                            // the ground under the bay
    void sea();                                              // one step of the wave
    void press(Flow& f, std::vector<ObjectId>& near);
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    int dam_ = -1, tick_ = 0, still_ = 0, blow_ = 0;
    bool broken_ = false;
    std::vector<ObjectId> nearLake_, nearBay_, nearLava_;
    std::vector<uint8_t> crater_;                            // squares inside the rim
    float fire_ = -1;                                        // seconds since the eruption began
    std::vector<uint8_t> open_;                              // squares of the bay that are always under water
    std::vector<float> tired_;                               // 0 to 1: how fast the wave runs dry there, because it has come far enough
    float age_ = -1;                                         // of the wave, seconds
    std::vector<Drain> drain_;                               // for every square
    std::vector<uint32_t> rock_;                             // per column of squares: what no block covers when the dam is whole. There it meets the cliff
    std::string news_;
    std::mt19937 rng_{23};
};
} // namespace fr
