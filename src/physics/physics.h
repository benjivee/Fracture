#pragma once
// Wraps Jolt Physics. Owns every physical object in the world and steps the simulation
// at a fixed rate, independent of the display frame rate.
#include "materials/materials.h"
#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystem.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <glm/gtc/quaternion.hpp>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <vector>

namespace fr {

inline JPH::Vec3 toJolt(glm::vec3 v) { return {v.x, v.y, v.z}; }
inline JPH::Quat toJolt(glm::quat q) { return {q.x, q.y, q.z, q.w}; }
inline glm::vec3 toGlm(JPH::Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
inline glm::quat toGlm(JPH::Quat q) { return {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}; }

namespace layer {
constexpr JPH::ObjectLayer Static = 0, Moving = 1, Player = 2, Held = 3, Count = 4;
}

enum class ShapeKind { Box, Sphere, Cylinder, Barrel, Rock, Cell, Land };     // Land: one of the hills, see land.h

struct Transform {
    glm::vec3 pos{0};
    glm::quat rot{1, 0, 0, 0};
};

struct ObjectDesc {
    const char* name = "Object";
    ShapeKind shape = ShapeKind::Box;
    glm::vec3 size{1};           // full size in metres
    MaterialId mat = MaterialId::Concrete;
    float fill = 1.0f;           // share of the volume that is solid; a crate or drum is hollow
    glm::vec3 tint{1};
    int surface = -1;            // texture override, -1 = the material's own
    float uvScale = 1.0f;
    bool dynamic = true;
    bool structural = false;     // part of a building: stands still until its supports fail
    bool fast = false;           // may never pass through a wall between two steps
    bool profile = false;        // drawn as an I-beam
    float armour = 0;            // joules a vehicle's frame soaks up in all; other things have none and just break
    float blast = 0;             // kilograms of explosive this goes off with when it is hit hard
    int word = 0;                // a sign: which word, see Sign
    int model = 0;               // drawn as this part of a car instead of a box, see CarPart in carbody.h
    int inside = 0;              // while the building is whole: 1 = hidden behind its walls, 2 = barely seen from afar, through the windows
    float buoy = 0;              // a closed hull: the share of its box that keeps water out
    bool sheet = false;      // sheet steel on a frame: a blast close by or one cut takes it off whole
    float light = 0;             // a lamp: glows when it is dark, while it still stands
    glm::vec3 belt{0};           // speed of a moving surface, metres a second
    int cell = -1;               // ShapeKind::Cell: which cut piece this is. ShapeKind::Land: which hill
    bool hung = false;           // a panel or a pane that is hung in front of a building: it carries nothing
    glm::vec2 bend{0};           // steel bars: how far they are bent, radians, toward their two thin sides
    Transform at;
};

using ObjectId = uint32_t;
constexpr ObjectId kNoObject = 0xffffffff;

struct Object {
    ObjectDesc desc;
    JPH::BodyID body;            // several objects share a body while they are still joined
    Transform prev, curr;        // last two physics steps, blended for drawing
    Transform local;             // place within the body, when shared
    bool shared = false;
    float mass = 0;              // kg, 0 for fixed scenery
    bool alive = false;
    bool spawned = false;        // created by the player, so it counts toward the object limit
    bool debris = false;         // a broken-off piece
    bool pinned = false;         // a joint of the physics engine holds it, so never delete it silently
    float damage = 0;            // joules absorbed so far
    float squash = 0, squashSpeed = 0;   // rubber, for drawing
};

// Two things hitting each other, recorded before the physics engine responds.
struct Impact {
    ObjectId a, b;
    JPH::BodyID bodyA, bodyB;
    glm::vec3 point, normal;     // normal points from a to b
    float speed, mass;           // closing speed, and the mass that takes part
    glm::vec3 velA, velB, spinA, spinB;
};

// One straight piece of a bent bar, relative to the bar's own centre.
struct BarPiece { Transform at; glm::vec3 size; };
std::vector<BarPiece> barPieces(glm::vec3 size, glm::vec2 bend);

struct RayHit {
    ObjectId object = kNoObject;
    glm::vec3 point{0};
    float distance = 0;
};

struct Probe { ObjectId object = kNoObject; glm::vec3 point{0}, normal{0, 1, 0}; float distance = 0; };

struct PhysicsSettings {
    float gravity = 9.81f;
    float timeScale = 1.0f;
    float frictionScale = 1.0f;
    float bounceScale = 1.0f;
    bool operator==(const PhysicsSettings&) const = default;
};

float shapeVolume(ShapeKind kind, glm::vec3 size);

class Physics {
public:
    static constexpr float kStep = 1.0f / 60.0f;
    static constexpr uint64_t kUnstoppable = 1;              // user data of a body that is being driven
    static constexpr int kMaxSpawned = 800;

    Physics();
    ~Physics();
    Physics(const Physics&) = delete;
    Physics& operator=(const Physics&) = delete;

    ObjectId add(const ObjectDesc& d, bool spawned = false);
    void remove(ObjectId id);
    // Moves whole sets of objects into new bodies, one body per set. Every object that shares a body with
    // one of them must be in a set too. Speeds carry over. This is how a building part breaks loose.
    struct Group { std::vector<ObjectId> members; bool dynamic = true; };
    void regroup(const std::vector<Group>& groups);
    ObjectId addLoose(const ObjectDesc& d, const Object* from);   // no body yet: pass it to regroup() next
    void reshape(ObjectId id);                               // after changing desc.bend
    float bodyMass(ObjectId id) const;                       // of everything that moves together with it
    std::vector<ObjectId> bodyMembers(ObjectId id) const;
    static constexpr unsigned kMaxBodies = 66000;
    bool crowded() const { return system_.GetNumBodies() > kMaxBodies - 3000; }     // no room for more rubble
    std::vector<Impact> takeImpacts();
    struct Rest { JPH::BodyID body; ObjectId on; };
    std::vector<Rest> takeRests();                           // loose bodies lying on building parts this step
    void move(ObjectId id, glm::vec3 to);                    // slides a fixed object, such as a door
    void pose(ObjectId id, const Transform& to);             // shifts and tilts a fixed object a little. Wakes nothing: see wake()
    void setBelt(ObjectId id, glm::vec3 speed);
    void loosen(ObjectId id);                                // turns a fixed object into a loose one
    // Holes in the ground, see dig.h. Of a fixed box only these rectangles stay (x and z of two corners, in the world); a hill gets other triangles;
    // and a patch of new ground, known by a number, that counts as part of `as`.
    void punch(ObjectId id, const std::vector<glm::vec4>& left);
    void skin(ObjectId id, const std::vector<glm::vec3>& triangles);
    void patch(int key, const std::vector<glm::vec3>& triangles, ObjectId as);
    void wake(glm::vec3 lo, glm::vec3 hi);
    std::function<std::optional<float>(glm::vec2)> dug;      // how high the ground is now where it was dug up
    void moveAnchor(ObjectId id, glm::vec3 anchor);          // drags the top end of a rope
    void discard(ObjectId id);                               // forget an object whose body is already gone
    void clear();
    void tie(ObjectId id, glm::vec3 anchor, float length);   // hangs an object on a rope

    void untie(ObjectId id);

    void settle(bool asleep = true);                         // puts every object to sleep, or wakes it
    void step();                                             // exactly one fixed step
    void apply(const PhysicsSettings& s);
    const PhysicsSettings& settings() const { return settings_; }

    std::optional<RayHit> raycast(glm::vec3 from, glm::vec3 dir, float maxDist) const;
    std::vector<RayHit> raycastAll(glm::vec3 from, glm::vec3 dir, float maxDist) const;   // everything in the way, nearest first
    std::optional<Probe> probe(glm::vec3 from, glm::vec3 dir, float maxDist, ObjectId own) const;   // a ray that passes through everything joined to `own`
    std::vector<std::pair<ObjectId, glm::vec3>> inside(glm::vec3 middle, glm::vec3 half, glm::quat rot, ObjectId own) const;   // what touches a box, and where, apart from `own`
    float cameraClearance(glm::vec3 from, glm::vec3 dir, float maxDist, float radius) const;

    const std::vector<Object>& objects() const { return objects_; }
    Object* get(ObjectId id) { return id < objects_.size() && objects_[id].alive ? &objects_[id] : nullptr; }
    // Where things are and how big they look, packed tightly: going through all of it costs a tenth of going through the objects.
    struct Spot { glm::vec3 pos{0}; float reach = 0, across = 0; };       // longest side; middle side
    const std::vector<Spot>& spots() const { return spots_; }            // by object number; numbers not in use hold old values
    const std::vector<ObjectId>& movers() const { return movers_; }      // what was awake in the last step
    // For the replays: what was added, removed or changed its looks since the last call, and how often everything was cleared.
    std::vector<ObjectId> takeTouched() const { return std::exchange(touched_, {}); }
    int era() const { return era_; }
    int spawnedCount() const { return static_cast<int>(spawnOrder_.size()); }
    int movingCount() const { return moving_; }
    JPH::BodyInterface& bodies() { return system_.GetBodyInterface(); }
    JPH::PhysicsSystem& system() { return system_; }
    JPH::TempAllocator& temp() { return *temp_; }

    struct Rope { ObjectId object; glm::vec3 anchor; float length; };
    const std::vector<Rope>& ropes() const { return ropes_; }

private:
    JPH::BroadPhaseLayerInterfaceTable bpLayers_;
    JPH::ObjectLayerPairFilterTable pairs_;
    std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilterTable> bpFilter_;
    std::unique_ptr<JPH::TempAllocatorImpl> temp_;
    std::unique_ptr<JPH::JobSystem> jobs_;
    JPH::PhysicsSystem system_;
    std::vector<Object> objects_;
    std::vector<Spot> spots_;
    mutable std::vector<ObjectId> touched_;
    int era_ = 0;
    std::vector<ObjectId> movers_;                           // what moved in the last step, in order
    std::vector<ObjectId> free_, limbo_;                     // limbo: numbers that may be reused from the next step
    std::deque<ObjectId> spawnOrder_;
    std::vector<Rope> ropes_;
    std::vector<JPH::Ref<JPH::Constraint>> ropeJoints_;
    PhysicsSettings settings_;
    int moving_ = 0;
    class Listener;
    std::unique_ptr<Listener> listener_;
    std::unordered_map<uint32_t, std::vector<ObjectId>> shared_;   // body number to its members
    std::unordered_map<int, JPH::BodyID> patches_;
    std::vector<ObjectId> owner_;                            // body index to the first object in it
};

// The points of the shared rock shape, used by both physics and rendering. Fits a 1 m cube.
const std::vector<glm::vec3>& rockPoints();

} // namespace fr
