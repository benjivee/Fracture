#include "physics/physics.h"
#include <Jolt/Core/Factory.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <cmath>
#include <thread>

namespace fr {
using namespace JPH;

namespace {
int gUsers = 0;
void joltInit() {
    if (gUsers++) return;
    RegisterDefaultAllocator();
    Factory::sInstance = new Factory();
    RegisterTypes();
}
void joltShutdown() {
    if (--gUsers) return;
    UnregisterTypes();
    delete Factory::sInstance;
    Factory::sInstance = nullptr;
}

ShapeRefC makeShape(ShapeKind kind, glm::vec3 size) {
    const glm::vec3 h = size * 0.5f;
    const float smallest = std::min({h.x, h.y, h.z});
    const float radius = std::min(0.02f, smallest * 0.2f);
    switch (kind) {
    case ShapeKind::Box: return new BoxShape(toJolt(h), radius);
    case ShapeKind::Sphere: return new SphereShape(h.x);
    case ShapeKind::Cylinder:
    case ShapeKind::Barrel: return new CylinderShape(h.y, h.x, radius);
    case ShapeKind::Rock: {
        Array<Vec3> pts;
        for (glm::vec3 p : rockPoints()) pts.push_back(toJolt(p * size));
        ConvexHullShapeSettings s(pts, radius);
        auto r = s.Create();
        if (!r.HasError()) return r.Get();
        return new SphereShape(h.x);
    }
    }
    return new BoxShape(toJolt(h));
}

class IgnorePlayer final : public ObjectLayerFilter {
public:
    bool ShouldCollide(ObjectLayer l) const override { return l != layer::Player; }
};
class OnlyStatic final : public ObjectLayerFilter {
public:
    bool ShouldCollide(ObjectLayer l) const override { return l == layer::Static; }
};
} // namespace

const std::vector<glm::vec3>& rockPoints() {
    static const std::vector<glm::vec3> pts = [] {
        std::vector<glm::vec3> v;
        const float g = 1.6180340f;
        const glm::vec3 base[12] = {{-1, g, 0}, {1, g, 0}, {-1, -g, 0}, {1, -g, 0}, {0, -1, g}, {0, 1, g},
                                    {0, -1, -g}, {0, 1, -g}, {g, 0, -1}, {g, 0, 1}, {-g, 0, -1}, {-g, 0, 1}};
        const float wobble[12] = {.92f, .78f, .84f, .95f, .8f, .97f, .9f, .82f, .98f, .76f, .88f, .93f};
        for (int i = 0; i < 12; ++i) v.push_back(glm::normalize(base[i]) * 0.5f * wobble[i]);
        return v;
    }();
    return pts;
}

float shapeVolume(ShapeKind kind, glm::vec3 s) {
    constexpr float pi = 3.14159265f;
    switch (kind) {
    case ShapeKind::Box: return s.x * s.y * s.z;
    case ShapeKind::Sphere: return pi / 6.0f * s.x * s.x * s.x;
    case ShapeKind::Cylinder:
    case ShapeKind::Barrel: return pi * 0.25f * s.x * s.x * s.y;
    case ShapeKind::Rock: return makeShape(kind, s)->GetVolume();
    }
    return 0;
}

Physics::Physics() : bpLayers_((joltInit(), layer::Count), 2), pairs_(layer::Count) {
    const BroadPhaseLayer still(0), moving(1);
    bpLayers_.MapObjectToBroadPhaseLayer(layer::Static, still);
    for (ObjectLayer l : {layer::Moving, layer::Player, layer::Held}) bpLayers_.MapObjectToBroadPhaseLayer(l, moving);
    pairs_.EnableCollision(layer::Static, layer::Moving);
    pairs_.EnableCollision(layer::Static, layer::Player);
    pairs_.EnableCollision(layer::Static, layer::Held);
    pairs_.EnableCollision(layer::Moving, layer::Moving);
    pairs_.EnableCollision(layer::Moving, layer::Player);
    pairs_.EnableCollision(layer::Moving, layer::Held);
    bpFilter_ = std::make_unique<ObjectVsBroadPhaseLayerFilterTable>(bpLayers_, 2, pairs_, layer::Count);
    temp_ = std::make_unique<TempAllocatorImpl>(64 * 1024 * 1024);
    const int threads = std::clamp(static_cast<int>(std::thread::hardware_concurrency()) - 1, 1, 12);
    jobs_ = std::make_unique<JobSystemThreadPool>(cMaxPhysicsJobs, cMaxPhysicsBarriers, threads);
    system_.Init(10240, 0, 65536, 20480, bpLayers_, *bpFilter_, pairs_);
    // Tighter than the defaults, because loose tolerances topple walls made of small bricks.
    JPH::PhysicsSettings ps = system_.GetPhysicsSettings();
    ps.mPenetrationSlop = 0.004f;
    ps.mSpeculativeContactDistance = 0.01f;
    ps.mNumVelocitySteps = 14;
    ps.mNumPositionSteps = 4;
    system_.SetPhysicsSettings(ps);
    apply(settings_);
}

Physics::~Physics() {
    clear();
    jobs_.reset();
    temp_.reset();
    joltShutdown();
}

ObjectId Physics::add(const ObjectDesc& d, bool spawned) {
    if (spawned && static_cast<int>(spawnOrder_.size()) >= kMaxSpawned) remove(spawnOrder_.front());

    const Material& m = material(d.mat);
    BodyCreationSettings bc(makeShape(d.shape, d.size), toJolt(d.at.pos), toJolt(d.at.rot),
                            d.dynamic ? EMotionType::Dynamic : EMotionType::Static,
                            d.dynamic ? layer::Moving : layer::Static);
    bc.mFriction = m.friction * settings_.frictionScale;
    bc.mRestitution = std::min(1.0f, m.restitution * settings_.bounceScale);
    float mass = 0;
    if (d.dynamic) {
        mass = m.density * shapeVolume(d.shape, d.size) * d.fill;
        bc.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
        bc.mMassPropertiesOverride.mMass = mass;
        bc.mLinearDamping = 0.02f;
        bc.mAngularDamping = 0.05f;
        const float smallest = std::min({d.size.x, d.size.y, d.size.z});
        if (smallest < 0.3f) bc.mMotionQuality = EMotionQuality::LinearCast; // thin or small: no tunnelling
    }
    const BodyID body = bodies().CreateAndAddBody(bc, d.dynamic ? EActivation::Activate : EActivation::DontActivate);
    if (body.IsInvalid()) return kNoObject;

    ObjectId id;
    if (!free_.empty()) { id = free_.back(); free_.pop_back(); }
    else { id = static_cast<ObjectId>(objects_.size()); objects_.emplace_back(); }
    objects_[id] = Object{d, body, d.at, d.at, mass, true, spawned};
    if (spawned) spawnOrder_.push_back(id);
    return id;
}

void Physics::remove(ObjectId id) {
    Object* o = get(id);
    if (!o) return;
    bodies().ActivateBodiesInAABox(bodies().GetTransformedShape(o->body).GetWorldSpaceBounds(), {}, {});
    for (size_t i = 0; i < ropes_.size();) {
        if (ropes_[i].object != id) { ++i; continue; }
        system_.RemoveConstraint(ropeJoints_[i]);
        ropes_.erase(ropes_.begin() + static_cast<long>(i));
        ropeJoints_.erase(ropeJoints_.begin() + static_cast<long>(i));
    }
    bodies().RemoveBody(o->body);
    bodies().DestroyBody(o->body);
    o->alive = false;
    if (o->spawned) std::erase(spawnOrder_, id);
    free_.push_back(id);
}

void Physics::clear() {
    for (ObjectId i = 0; i < objects_.size(); ++i) remove(i);
    objects_.clear();
    free_.clear();
    spawnOrder_.clear();
}

void Physics::tie(ObjectId id, glm::vec3 anchor, float length) {
    Object* o = get(id);
    if (!o) return;
    DistanceConstraintSettings s;
    s.mSpace = EConstraintSpace::WorldSpace;
    s.mPoint1 = toJolt(anchor);
    s.mPoint2 = toJolt(o->curr.pos + glm::vec3(0, o->desc.size.y * 0.5f, 0));
    s.mMinDistance = 0;
    s.mMaxDistance = length;
    Ref<Constraint> c;
    {
        BodyLockWrite lock(system_.GetBodyLockInterface(), o->body);
        if (!lock.Succeeded()) return;
        c = s.Create(Body::sFixedToWorld, lock.GetBody());
    }
    system_.AddConstraint(c);
    ropes_.push_back({id, anchor});
    ropeJoints_.push_back(c);
}

void Physics::settle(bool asleep) {
    for (const Object& o : objects_) {
        if (!o.alive || !o.desc.dynamic) continue;
        if (asleep) bodies().DeactivateBody(o.body);
        else bodies().ActivateBody(o.body);
    }
}

void Physics::step() {
    for (Object& o : objects_) if (o.alive) o.prev = o.curr;
    system_.Update(kStep, 1, temp_.get(), jobs_.get());
    BodyInterface& bi = bodies();
    moving_ = 0;
    for (ObjectId i = 0; i < objects_.size(); ++i) {
        Object& o = objects_[i];
        if (!o.alive || !o.desc.dynamic || !bi.IsActive(o.body)) continue;
        ++moving_;
        RVec3 p; Quat q;
        bi.GetPositionAndRotation(o.body, p, q);
        o.curr = {toGlm(p), toGlm(q)};
        if (o.curr.pos.y < -30.0f) remove(i); // fell out of the world
    }
}

void Physics::apply(const fr::PhysicsSettings& s) {
    const bool surfaces = s.frictionScale != settings_.frictionScale || s.bounceScale != settings_.bounceScale;
    const bool gravity = s.gravity != settings_.gravity;
    settings_ = s;
    system_.SetGravity(Vec3(0, -s.gravity, 0));
    if (!surfaces && !gravity) return;
    for (Object& o : objects_) {
        if (!o.alive) continue;
        const Material& m = material(o.desc.mat);
        bodies().SetFriction(o.body, m.friction * s.frictionScale);
        bodies().SetRestitution(o.body, std::min(1.0f, m.restitution * s.bounceScale));
        if (o.desc.dynamic) bodies().ActivateBody(o.body);
    }
}

std::optional<RayHit> Physics::raycast(glm::vec3 from, glm::vec3 dir, float maxDist) const {
    RRayCast ray(toJolt(from), toJolt(dir * maxDist));
    RayCastResult r;
    if (!system_.GetNarrowPhaseQuery().CastRay(ray, r, {}, IgnorePlayer())) return std::nullopt;
    RayHit h;
    h.distance = r.mFraction * maxDist;
    h.point = from + dir * h.distance;
    for (ObjectId i = 0; i < objects_.size(); ++i)
        if (objects_[i].alive && objects_[i].body == r.mBodyID) { h.object = i; break; }
    return h;
}

float Physics::cameraClearance(glm::vec3 from, glm::vec3 dir, float maxDist, float radius) const {
    RefConst<Shape> ball = new SphereShape(radius);
    RShapeCast cast = RShapeCast::sFromWorldTransform(ball, Vec3::sReplicate(1.0f), RMat44::sTranslation(toJolt(from)),
                                                      toJolt(dir * maxDist));
    ClosestHitCollisionCollector<CastShapeCollector> hit;
    system_.GetNarrowPhaseQuery().CastShape(cast, {}, RVec3::sZero(), hit, {}, OnlyStatic());
    return hit.HadHit() ? hit.mHit.mFraction * maxDist : maxDist;
}
} // namespace fr
