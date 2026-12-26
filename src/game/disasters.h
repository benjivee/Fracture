#pragma once
// Tornado, earthquake and meteors. They use the same forces as everything else: wind that pushes and tears, ground that sways under the
// load solver, and blasts. The nuclear bombs that planes drop are here as well (nuke.cpp). How they look and sound is in armoury.cpp and hearing.cpp.
#include "destruction/fire.h"

namespace fr {
class Disasters {
public:
    enum class Kind { Tornado, Quake, Meteor, Shower, Flood, Tsunami, Volcano, Count };      // the last three: see slides.h
    static constexpr const char* kNames[] = {"Tornado", "Earthquake", "Meteor", "Meteor shower", "Break the dam", "Tsunami", "Volcano"};
    static constexpr float kFunnel = 95;                     // how high the tornado reaches, metres
    struct Tornado { glm::vec3 at{0}, goal{0}; float left = 0, age = 0; std::vector<int> visited; };
    struct Quake { glm::vec3 at{0}; float left = 0, age = 0; };
    struct Meteor { glm::vec3 pos{0}, prev{0}, vel{0}; float size = 1, wait = 0; int holes = 0; bool heard = false; float arc = 0; };   // size: metres across; arc: how it is pulled down, metres a second squared

    // A nuclear bomb: it falls like any bomb. Then a fireball burns away what is close, a wave runs outwards and breaks what is further off,
    // and a cloud stands over the place for a while.
    static constexpr float kFireball = 24, kRuin = 58, kWave = 115, kWaveSpeed = 62, kCloud = 50;    // metres, metres a second, seconds
    struct Nuke { glm::vec3 pos{0}, prev{0}, vel{0}; };
    struct Cloud { glm::vec3 at{0}; float age = 0; };
    bool dropNuke(glm::vec3 from, glm::vec3 vel);            // false while the last one is still at work
    void burst(glm::vec3 at);                                // one goes off here and now
    bool armed() const { return nukes_.empty() && waves_.empty() && rest_ <= 0; }
    std::optional<glm::vec3> fallsTo(glm::vec3 from, glm::vec3 vel) const;           // where one would land
    const std::vector<Nuke>& nukes() const { return nukes_; }
    const std::vector<Cloud>& clouds() const { return clouds_; }
    const std::vector<glm::vec3>& scars() const { return scars_; }                   // burnt ground

    Disasters(Physics& p, Destruction& d, Fire& f) : physics_(p), destruction_(d), fire_(f) {}
    std::string start(Kind k, glm::vec3 target, glm::vec3 player);     // returns what to tell the player
    void toss(glm::vec3 from, glm::vec3 vel, float size) { if (meteors_.size() < 40) meteors_.push_back({from, from, vel, size, 0, 0, false, 9.81f}); }      // a glowing rock from the volcano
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
    void nuclear();
    struct Wave { glm::vec3 at; float reach = 0; std::vector<std::pair<float, ObjectId>> all; size_t next = 0; };    // all: what stood around, nearest first
    void run(Wave& w);
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    Fire& fire_;
    std::optional<Tornado> tornado_;
    std::optional<Quake> quake_;
    std::vector<Meteor> meteors_;
    std::vector<Nuke> nukes_;
    std::vector<Wave> waves_;
    std::vector<Cloud> clouds_;
    std::vector<glm::vec3> scars_;
    float rest_ = 0;                                         // seconds until the next bomb is armed
    std::vector<ObjectId> near_;                             // what the tornado can reach now
    int tick_ = 0;
    std::mt19937 rng_{41};
};
} // namespace fr
