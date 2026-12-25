#pragma once
// The world: the Industrial District with its streets, buildings, machines you can use and loose goods, and the city
// that joins it in the east (city.cpp). Harbor Bay and Green Valley lie south and north of the city (regions.cpp), the Military Base in the north east (military.cpp),
// Frost Peak and Red Canyon at the two ends of the main street (wilds.cpp). The Stage 1 and 2 test yard is one of the blocks of the district.
#include "game/building.h"
#include "game/region_buildings.h"
#include "game/water.h"
#include "render/item.h"
#include <array>
#include <functional>
#include <string>

namespace fr {
class District {
public:
    struct Place { const char* name; glm::vec3 at; float yaw; float pitch = 0.04f; bool indoors = false; };
    struct Area { const char* name; glm::vec2 lo, hi; glm::vec3 tint; };        // a region, with its colour on the map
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
    int dam() const { return dam_; }                         // which building it is
    bool takeGun() { return std::exchange(fired_, false); }  // the snow gun was fired
    const std::vector<Water::Pool>& pools() const { return pools_; }
    void moving(std::vector<DrawItem>& out) const;           // things that turn, for drawing
    void wind(float speed) { mill_.speed = 0.25f + 0.09f * speed; }
    std::string takeNews() { return std::exchange(news_, {}); }
    std::optional<glm::vec3> takeRide() { return std::exchange(ride_, std::nullopt); }     // where the lift lets the player out
    std::optional<glm::vec3> takeRing() { return std::exchange(rang_, std::nullopt); }     // the church bell
    static const std::vector<glm::vec3>& finds();            // golden gears hidden about the map
    static const char* regionAt(glm::vec3 p);
    static const std::array<Area, 10>& areas();
    // Travelling (travel.cpp). `landing`: free ground at or beside a spot, with a view of it. `arrive`: a place, or free ground
    // beside it when it has fallen or is blocked.
    std::optional<Place> landing(glm::vec2 to, float yaw = 0) const;
    std::optional<Place> arrive(const Place& p) const;
    static constexpr glm::vec2 kLo{-324, -290}, kHi{844, 292};               // the whole map
    static constexpr glm::vec2 kCityLo{96, -80}, kCityHi{452, 94};
    static constexpr glm::vec2 kDistrictLo{-44, -36}, kDistrictHi{96, 78};

private:
    std::optional<glm::vec3> groundAt(glm::vec2 p) const;    // where someone can stand under the open sky
    void city();                                             // city.cpp, like the two below
    void cityGround();
    void cityStreets();
    void downtown();
    struct Soil { float top; int surface; glm::vec3 tint; bool operator==(const Soil&) const = default; };
    void pave(std::vector<float> xs, std::vector<float> zs, const std::function<Soil(float, float)>& use);   // regions.cpp, like the rest here
    void sea(glm::vec2 lo, glm::vec2 hi, float level);
    void harbour();
    void valley();
    void base();                                             // military.cpp
    void drawRadar(std::vector<DrawItem>& out) const;
    void hills(int which, int surface, int rock, glm::vec3 tint);        // wilds.cpp, like the six below
    void street(glm::vec2 lo, glm::vec2 hi, glm::vec3 tint);
    void frost();
    void desert();
    void country();                                          // what lies between the regions
    bool liftRuns() const;
    glm::vec3 cabin(float t) const;
    void stepLift();
    void drawLift(std::vector<DrawItem>& out) const;
    void stepRegions();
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
    std::vector<Water::Pool> pools_;
    struct Mill { ObjectId axle = kNoObject; glm::vec3 at{0}; float turn = 0, speed = 0.4f; } mill_;
    Mill radar_;
    Freighter ship_{-1, {}};
    ObjectId bell_ = kNoObject, ring_ = kNoObject;
    std::vector<ObjectId> stops(ObjectId id) const;
    int nextStop(ObjectId id, const std::vector<ObjectId>& s) const;
    std::optional<glm::vec3> ride_, rang_;
    struct Lift { std::vector<ObjectId> arms; std::vector<glm::vec3> at; ObjectId button = kNoObject, back = kNoObject; glm::vec3 up{0}, down{0}; float turn = 0; bool whole = true; } lift_;
    ObjectId gun_ = kNoObject;
    bool fired_ = false;
    int dam_ = -1;
    std::string news_;
    int tick_ = 0;
    struct Door { ObjectId panel = kNoObject, button = kNoObject, lintel = kNoObject; glm::vec3 shut{0}, slide{0}; float open = 0; bool want = false; } door_;
    struct Crane { ObjectId ball = kNoObject, trolley = kNoObject, button = kNoObject; float x = 0, speed = 0, lo = 0, hi = 0; bool right = false; } crane_;
    struct Belt { std::vector<ObjectId> belts; ObjectId button = kNoObject; bool on = false; } belt_;
};
} // namespace fr
