#pragma once
// The world: the Industrial District with its streets, buildings, machines you can use and loose goods, and the city
// that joins it in the east (city.cpp). The Stage 1 and 2 test yard is one of the blocks of the district.
#include "game/building.h"
#include "render/item.h"
#include <string>

namespace fr {
class District {
public:
    struct Place { const char* name; glm::vec3 at; float yaw; float pitch = 0.04f; };
    struct Road { glm::vec2 lo, hi; };                      // roads, for the map
    District(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}

    void build();                                            // also the "reset everything" feature
    void step();                                             // one fixed physics step: doors, crane, belt
    const char* hint(ObjectId id) const;                     // what E does here, or null
    bool isCrane(ObjectId id) const { return id == crane_.button; }
    std::string use(ObjectId id);                            // returns what to tell the player
    const std::vector<DrawItem>& paint() const { return paint_; }   // road markings: seen, not felt
    const std::vector<Place>& places() const { return places_; }
    const std::vector<Road>& roads() const { return roads_; }
    Building office;
    static constexpr glm::vec2 kLo{-44, -80}, kHi{452, 94};                 // the whole map
    static constexpr glm::vec2 kDistrictLo{-44, -36}, kDistrictHi{96, 78};

private:
    void city();                                             // city.cpp, like the two below
    void cityGround();
    void cityStreets();
    void downtown();
    void ground();
    void streets();
    void surroundings();
    void goods();
    void machines();
    ObjectId fixed(const char* name, glm::vec3 at, glm::vec3 size, MaterialId m, int surface = -1, glm::vec3 tint = glm::vec3(1), glm::quat rot = {1, 0, 0, 0});
    ObjectId loose(int item, MaterialId m, glm::vec3 at, float yaw = 0, float scale = 1);
    ObjectId drum(glm::vec3 at, bool fuel, glm::vec3 tint);
    void line(glm::vec3 at, glm::vec3 size, glm::vec3 tint = glm::vec3(0.80f));   // paint on the road
    void hall(glm::vec3 at, glm::vec3 size, glm::vec3 tint);   // scenery beyond the wall
    void pallet(glm::vec3 at, int kind);
    ObjectId control(glm::vec3 at);

    Physics& physics_;
    Destruction& destruction_;
    std::vector<DrawItem> paint_;
    std::vector<Place> places_;
    std::vector<Road> roads_;
    struct Door { ObjectId panel = kNoObject, button = kNoObject, lintel = kNoObject; glm::vec3 shut{0}, slide{0}; float open = 0; bool want = false; } door_;
    struct Crane { ObjectId ball = kNoObject, trolley = kNoObject, button = kNoObject; float x = 0, speed = 0, lo = 0, hi = 0; bool right = false; } crane_;
    struct Belt { std::vector<ObjectId> belts; ObjectId button = kNoObject; bool on = false; } belt_;
};
} // namespace fr
