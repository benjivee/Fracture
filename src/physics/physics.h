#pragma once
// Wraps Jolt Physics. Owns every physical object in the world and steps the simulation
// at a fixed rate, independent of the display frame rate.
#include "materials/materials.h"
#include <Jolt/Jolt.h>
#include <Jolt/Core/JobSystemThreadPool.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/Body/BodyInterface.h>
#include <Jolt/Physics/Collision/BroadPhase/BroadPhaseLayerInterfaceTable.h>
#include <Jolt/Physics/Collision/BroadPhase/ObjectVsBroadPhaseLayerFilterTable.h>
#include <Jolt/Physics/Collision/ObjectLayerPairFilterTable.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <glm/gtc/quaternion.hpp>
#include <deque>
#include <memory>
#include <optional>
#include <vector>

namespace fr {

inline JPH::Vec3 toJolt(glm::vec3 v) { return {v.x, v.y, v.z}; }
inline JPH::Quat toJolt(glm::quat q) { return {q.x, q.y, q.z, q.w}; }
inline glm::vec3 toGlm(JPH::Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
inline glm::quat toGlm(JPH::Quat q) { return {q.GetW(), q.GetX(), q.GetY(), q.GetZ()}; }

namespace layer {
constexpr JPH::ObjectLayer Static = 0, Moving = 1, Player = 2, Held = 3, Count = 4;
}

enum class ShapeKind { Box, Sphere, Cylinder, Barrel, Rock };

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
    Transform at;
};

using ObjectId = uint32_t;
constexpr ObjectId kNoObject = 0xffffffff;

struct Object {
    ObjectDesc desc;
    JPH::BodyID body;
    Transform prev, curr;        // last two physics steps, blended for drawing
    float mass = 0;              // kg, 0 for fixed scenery
    bool alive = false;
    bool spawned = false;        // created by the player, so it counts toward the object limit
};

struct RayHit {
    ObjectId object = kNoObject;
    glm::vec3 point{0};
    float distance = 0;
};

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
    static constexpr int kMaxSpawned = 800;

    Physics();
    ~Physics();
    Physics(const Physics&) = delete;
    Physics& operator=(const Physics&) = delete;

    ObjectId add(const ObjectDesc& d, bool spawned = false);
    void remove(ObjectId id);
    void clear();
    void tie(ObjectId id, glm::vec3 anchor, float length);   // hangs an object on a rope

    void settle(bool asleep = true);                         // puts every object to sleep, or wakes it
    void step();                                             // exactly one fixed step
    void apply(const PhysicsSettings& s);
    const PhysicsSettings& settings() const { return settings_; }

    std::optional<RayHit> raycast(glm::vec3 from, glm::vec3 dir, float maxDist) const;
    float cameraClearance(glm::vec3 from, glm::vec3 dir, float maxDist, float radius) const;

    const std::vector<Object>& objects() const { return objects_; }
    Object* get(ObjectId id) { return id < objects_.size() && objects_[id].alive ? &objects_[id] : nullptr; }
    int spawnedCount() const { return static_cast<int>(spawnOrder_.size()); }
    int movingCount() const { return static_cast<int>(system_.GetNumActiveBodies(JPH::EBodyType::RigidBody)); }
    JPH::BodyInterface& bodies() { return system_.GetBodyInterface(); }
    JPH::PhysicsSystem& system() { return system_; }
    JPH::TempAllocator& temp() { return *temp_; }

    struct Rope { ObjectId object; glm::vec3 anchor; };
    const std::vector<Rope>& ropes() const { return ropes_; }

private:
    JPH::BroadPhaseLayerInterfaceTable bpLayers_;
    JPH::ObjectLayerPairFilterTable pairs_;
    std::unique_ptr<JPH::ObjectVsBroadPhaseLayerFilterTable> bpFilter_;
    std::unique_ptr<JPH::TempAllocatorImpl> temp_;
    std::unique_ptr<JPH::JobSystemThreadPool> jobs_;
    JPH::PhysicsSystem system_;
    std::vector<Object> objects_;
    std::vector<ObjectId> free_;
    std::deque<ObjectId> spawnOrder_;
    std::vector<Rope> ropes_;
    std::vector<JPH::Ref<JPH::Constraint>> ropeJoints_;
    PhysicsSettings settings_;
};

// The points of the shared rock shape, used by both physics and rendering. Fits a 1 m cube.
const std::vector<glm::vec3>& rockPoints();

} // namespace fr
