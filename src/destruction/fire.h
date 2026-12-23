#pragma once
// Fire. Wood, plastic and rubber catch it from heat, burn for a while, pass it on and are gone. What rested on them falls.
// Fuel goes off, and glass cracks. Everything else only gets sooty.
#include "destruction/destruction.h"

namespace fr {
class Fire {
public:
    static constexpr int kMost = 140;                        // things burning at once; the rest has to wait its turn
    Fire(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}
    void clear() { flames_.clear(); heat_.clear(); soot_.clear(); }
    void heat(ObjectId id, float amount);                    // 1 sets dry wood alight. Below zero cools
    void heatAround(glm::vec3 at, float reach, float amount);
    void step();                                             // one fixed physics step

    int burning() const { return static_cast<int>(flames_.size()); }
    bool burns(ObjectId id) const { for (const Flame& f : flames_) if (f.id == id) return true; return false; }
    float soot(ObjectId id) const { return id < soot_.size() ? soot_[id] : 0; }        // 0 clean, 1 black
    struct Flame { ObjectId id; float age, life; glm::vec3 at; bool dead = false; };
    const std::vector<Flame>& flames() const { return flames_; }
    static float ease(MaterialId m);                         // how easily it burns; 0 not at all

private:
    void ignite(ObjectId id);
    void spread(const Flame& f);
    Physics& physics_;
    Destruction& destruction_;
    std::vector<Flame> flames_;
    std::vector<float> heat_, soot_;                         // per object
    int tick_ = 0;
};
} // namespace fr
