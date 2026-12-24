#pragma once
// Tornado, earthquake and meteors. They use the same forces as everything else: wind that pushes and tears, ground that sways under the
// load solver, and blasts. How they look and sound is in armoury.cpp and hearing.cpp.
#include "destruction/fire.h"

namespace fr {
class Disasters {
public:
    enum class Kind { Tornado, Quake, Meteor, Shower, Count };
    static constexpr const char* kNames[] = {"Tornado", "Earthquake", "Meteor", "Meteor shower"};
    static constexpr float kFunnel = 95;                     // how high the tornado reaches, metres
    struct Tornado { glm::vec3 at{0}, goal{0}; float left = 0, age = 0; std::vector<int> visited; };
    struct Quake { glm::vec3 at{0}; float left = 0, age = 0; };
    struct Meteor { glm::vec3 pos{0}, prev{0}, vel{0}; float size = 1, wait = 0; int holes = 0; bool heard = false; };   // size: metres across

    Disasters(Physics& p, Destruction& d, Fire& f) : physics_(p), destruction_(d), fire_(f) {}
    std::string start(Kind k, glm::vec3 target, glm::vec3 player);     // returns what to tell the player
    void stop();                                             // the running ones end
    void clear();                                            // and nothing of them is left
    void step();                                             // one fixed physics step

    bool active() const { return tornado_ || quake_ || !meteors_.empty(); }
    const std::optional<Tornado>& tornado() const { return tornado_; }
    const std::optional<Quake>& quake() const { return quake_; }
    const std::vector<Meteor>& meteors() const { return meteors_; }
    glm::vec3 wind(glm::vec3 at) const;                      // of the tornado, metres a second
    float shaking(glm::vec3 at) const;                       // of the ground, 0 to 1

    float power = 1;                                         // player setting

private:
    void whirl();
    void sway();
    void fall();
    void land(const Meteor& m, glm::vec3 at);
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    Fire& fire_;
    std::optional<Tornado> tornado_;
    std::optional<Quake> quake_;
    std::vector<Meteor> meteors_;
    std::vector<ObjectId> near_;                             // what the tornado can reach now
    int tick_ = 0;
    std::mt19937 rng_{41};
};
} // namespace fr
