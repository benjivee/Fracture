#pragma once
// Vehicles: what they are made of, and how they drive. A vehicle is an ordinary bunch of joined parts, so it dents, sheds
// panels and gets thrown about like anything else. Rays stand in for the wheels: springs, grip and drive act where they touch.
#include "destruction/destruction.h"
#include "game/water.h"

namespace fr {
struct VehicleModel {
    struct Piece { const char* name; glm::vec3 at, size; MaterialId mat; glm::vec3 tint; float fill = 1; bool tough = false; float buoy = 0; bool round = false; };   // forward is +x, right is +z, 0 is the ground. A tint below 0 takes the paint. round: a tube lying along the vehicle
    struct Wheel { glm::vec3 at; float radius, wide; bool steers; };
    const char* name;
    const char* about;
    std::vector<Piece> pieces;                               // the first one is the frame: as long as it lasts, the vehicle drives
    std::vector<Wheel> wheels;
    glm::vec3 paint;
    float topSpeed, pull, grip;                              // metres a second, metres a second squared, friction
    float armour;                                            // joules the frame soaks up
    float hold;                                              // how much harder than usual its parts hold together
    glm::vec3 nose;                                          // the middle of its front edge
    glm::vec2 face;                                          // half the width and half the height of that edge
    glm::vec3 eye;                                           // the view from inside
    float back, up;                                          // where the following camera hangs
    bool tracks = false, rockets = false, boat = false;
    enum class Fly { No, Rotor, Wings } fly = Fly::No;
    float burn = 0;                                          // metres a second its afterburner can take it to; 0: has none
    float lift = 0, turn = 0;                                // aircraft: metres a second it needs to stay up, and radians a second it can turn
    bool cannon = false, nukes = false, crane = false;
    glm::vec3 mouth{0};                                      // where what it fires comes out, or the pivot of what turns on top of it
    bool armed() const { return rockets || cannon || nukes; }
};
enum class VehicleKind { Racer, Car, RamTruck, Bulldozer, RocketTruck, Crane, Tank, Helicopter, Count, PoliceCar = Count, Ambulance, FireTruck, Bus, Boat, Bomber, Jet, Airliner, Stealth, All };   // up to Count they are on the Q screen, the others stand in the city
const VehicleModel& vehicleModel(VehicleKind k);
// What flies has skins of its own, see render/airframe.h: the pieces of all aircraft in one row.
constexpr int kAirModel = 8;                                 // ObjectDesc::model of the first of them
int airPieces();
constexpr float kStealthSize = 0.94f;                        // the B-2 is drawn a little bigger than it is, so it fits through its gate
bool flies(int airPiece);                                    // whether it belongs to an aircraft, or to the tank or the crane
std::pair<VehicleKind, int> airPiece(int index);

struct DriveInput {
    float gas = 0, steer = 0;                                // steer: 1 = right
    bool brake = false, boost = false;                       // in the air: up and down
    glm::vec3 look{1, 0, 0};                                 // where the driver looks: turrets, cranes and planes turn that way
    bool swing = false;                                      // the wrecking ball gets a push, once
};

class Garage {
public:
    static constexpr int kMaxSpawned = 12;
    struct Vehicle {
        const VehicleModel* model = nullptr;
        ObjectId frame = kNoObject;
        glm::quat turn{1, 0, 0, 0};                          // from "forward is +x" to the frame's own axes
        struct Wheel { float drop = 0, before = 0, spin = 0, load = 0; };   // drop: how far it hangs below its usual place
        std::vector<Wheel> wheels;
        float steer = 0, run[2] = {0, 0};                    // run: how far each track has travelled
        bool boosting = false, grounded = false, flooded = false;
        float aim = 0, rise = 0;                             // of what turns on top, against the vehicle, radians
        float rotor = 0, power = 0;                          // where the rotor stands, and how fast it or the engine runs, 0 to 1
        float bank = 0, cruise = 0;                          // a plane: how it leans, and how fast it flies; 0 on the ground
        float throttle = 0, pull = 1;                        // of its engines, 0 to 1, and how many times its own weight the wings carry
        float burner = 0;                                    // of the afterburner, 0 to 1
        bool super = false;                                  // faster than sound
        glm::vec3 trail{0};                                  // up to here its boom has been let go
        bool stalling = false, sliding = false;              // too slow for its wings; tyres that have let go
        glm::vec3 going{0};                                  // the speed it was given in the last step
        int stunned = 0;                                     // steps it tumbles after flying into something
        ObjectId ball = kNoObject;
        float cable = 0;
        bool parked = false;                                 // belongs where it stands: never makes room for another
        bool away = false;                                   // over the edge of the map
        int calm = 0;                                        // steps without moving, with nobody in it
        int over = 0;                                        // steps spent lying on its side
    };
    Garage(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}
    void clear() { vehicles_.clear(); driving_ = -1; }

    // Puts a new one down with its wheels at height at.y. yaw 0 faces +x. False when something stands there.
    bool spawn(VehicleKind k, glm::vec3 at, float yaw, bool parked = false);
    // A new one to get into: in front of the player, or for a plane on a runway and for a boat on the water. See fetch.cpp.
    enum class Where { Here, Base, Airport, Harbour, Air };
    struct Fetched { ObjectId frame; Where where; glm::vec3 at; };
    std::optional<Fetched> fetch(VehicleKind k, glm::vec3 feet, float yaw);
    void launch();                                           // the driven plane was put down in the air: off it goes
    ObjectId frameOf(ObjectId part) const;                   // the frame of the vehicle this is part of, if it can be driven
    bool enter(ObjectId frame);
    glm::vec3 leave();                                       // returns a free spot beside it, for the driver's feet
    void upright();                                          // back on its wheels
    float reel();                                            // the next length of the crane's cable; returns it
    static glm::vec3 boom();                                 // the tip of the crane's boom, seen from its turntable
    glm::vec3 boomTip(const Vehicle& v) const;
    float height(const Vehicle& v) const;                    // of an aircraft above what is below it, up to 300 m
    glm::vec3 velocity(const Vehicle& v) const;
    void lift(const Vehicle& v, float height);               // sets it on top of what has buried it
    static constexpr glm::vec2 kSkyLo{-440, -640}, kSkyHi{960, 430};                       // planes turn back here
    static constexpr float kCeiling = 230;
    DriveInput input;
    const Water* water = nullptr;                            // engines stop in deep water, and boats need it
    float road = 1;                                          // grip of the ground: less when it is wet or white
    void step();                                             // before the physics

    const Vehicle* driven() const { return driving_ >= 0 ? &vehicles_[static_cast<size_t>(driving_)] : nullptr; }
    const std::vector<Vehicle>& vehicles() const { return vehicles_; }
    static constexpr float kSound = Destruction::kWave;      // metres a second. Slower than in the real world, or a jet would be over the edge of the map in three seconds
    std::optional<glm::vec3> takeBoom() { return std::exchange(boom_, std::nullopt); }     // the driver's jet went through the sound barrier here
    std::optional<glm::vec3> takeWreck() { return std::exchange(wreck_, std::nullopt); }   // the driver's vehicle blew up here
    glm::quat rotation(const Vehicle& v, float alpha) const;
    glm::vec3 place(const Vehicle& v, glm::vec3 at, float alpha) const;   // a point of the model, in the world
    float speed(const Vehicle& v) const;                     // forward, metres a second
    float health(const Vehicle& v) const;

private:
    void drop(size_t i);                                     // takes a vehicle away
    void sweep(glm::vec3 lo, glm::vec3 hi);
    bool clear(glm::vec3 from, float length) const;
    void drive(Vehicle& v, bool on);
    void hover(Vehicle& v, bool on);
    void glide(Vehicle& v, bool on);
    static float stallSpeed(const VehicleModel& m) { return m.lift * 0.82f; }
    void swing(Vehicle& v, bool on);
    bool crash(Vehicle& v);
    void turnTo(Vehicle& v, glm::quat want, float quick);
    std::vector<std::pair<ObjectId, glm::vec3>> front(const Vehicle& v, float way, float reach) const;
    void ram(const Vehicle& v, float fast);
    void shove(const Vehicle& v);
    Physics& physics_;
    Destruction& destruction_;
    std::vector<Vehicle> vehicles_;
    int driving_ = -1, tick_ = 0;
    std::optional<glm::vec3> wreck_, boom_;
};

void addCar(Destruction& d, glm::vec3 at, bool alongX, glm::vec3 paint, VehicleKind kind = VehicleKind::Car);   // a parked one, with real wheels until somebody drives it
} // namespace fr
