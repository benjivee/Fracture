#include "physics/physics.h"
#include "destruction/patterns.h"
#include "physics/land.h"
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Body/BodyFilter.h>
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ContactListener.h>
#include <Jolt/Physics/Collision/CollideShape.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/CylinderShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/StaticCompoundShape.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Constraints/DistanceConstraint.h>
#include <Jolt/RegisterTypes.h>
#include <algorithm>
#include <cmath>
#include <tuple>
#include <utility>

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
    case ShapeKind::Cell: case ShapeKind::Land: break;     // need their number, see shapeOf()
    }
    return new BoxShape(toJolt(h));
}

// The skin of open ground.
ShapeRefC skinOf(const std::vector<glm::vec3>& t) {
    TriangleList all;
    for (size_t i = 0; i + 2 < t.size(); i += 3) all.push_back(Triangle(Float3(t[i].x, t[i].y, t[i].z), Float3(t[i + 1].x, t[i + 1].y, t[i + 1].z), Float3(t[i + 2].x, t[i + 2].y, t[i + 2].z)));
    MeshShapeSettings s(all);
    s.mActiveEdgeCosThresholdAngle = 0.90f;                  // things slide over the edges between two triangles without stumbling
    if (auto r = s.Create(); !r.HasError()) return r.Get();
    return new BoxShape(Vec3(0.1f, 0.1f, 0.1f));
}
// The shape of one object. Every simple shape inside carries the object's number, so a hit can be traced back.
ShapeRefC shapeOf(const ObjectDesc& d, ObjectId id) {
    const uint64 tag = static_cast<uint64>(id) + 1;
    const float density = material(d.mat).density * d.fill;
    auto mark = [&](ShapeRefC s) {
        Shape* w = const_cast<Shape*>(s.GetPtr());
        w->SetUserData(tag);
        if (w->GetType() == EShapeType::Convex) static_cast<ConvexShape*>(w)->SetDensity(density);
        return s;
    };
    if (d.shape == ShapeKind::Land && d.cell >= land::Count) return mark(new BoxShape(Vec3(0.05f, 0.05f, 0.05f)));        // stands for a hole
    if (d.shape == ShapeKind::Land) return mark(skinOf(land::grid(d.cell).triangles()));
    if (d.shape == ShapeKind::Cell) {
        Array<Vec3> pts;
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (glm::vec3 p : cellMesh(d.cell).points) {
            pts.push_back(toJolt(p * d.size));
            lo = glm::min(lo, p * d.size);
            hi = glm::max(hi, p * d.size);
        }
        const glm::vec3 e = hi - lo;
        ConvexHullShapeSettings s(pts, std::min(0.01f, std::min({e.x, e.y, e.z}) * 0.1f));
        auto r = s.Create();
        if (!r.HasError()) return mark(r.Get());
        return mark(new BoxShape(toJolt(glm::max(e * 0.4f, glm::vec3(0.004f))), 0.001f));   // a sliver too thin for a hull
    }
    if (d.shape == ShapeKind::Box && d.bend != glm::vec2(0)) {
        StaticCompoundShapeSettings s;
        for (const BarPiece& p : barPieces(d.size, d.bend)) s.AddShape(toJolt(p.at.pos), toJolt(p.at.rot), mark(makeShape(ShapeKind::Box, p.size)));
        auto r = s.Create();
        if (!r.HasError()) return r.Get();
    }
    if (d.word >= 65536 && (d.shape == ShapeKind::Box || d.shape == ShapeKind::Cylinder)) {      // sloped roofs, cones and wedges: as solid as they look, see Kit::slant and Kit::wedge
        Array<Vec3> pts;
        auto put = [&](float x, float y, float z) {          // -1 .. 1, the same sums as in mesh.vert
            glm::vec3 q = glm::vec3(x, y, z) * d.size * 0.5f;
            if (d.word >= 131072) q.x *= 1 - (static_cast<float>(d.word & 255) - 128) / 127.0f * z;
            else {
                auto in = [&](int shift) { return static_cast<float>(d.word >> shift & 15) / 16.0f; };
                const float h = y * 0.5f + 0.5f, u = x * 0.5f + 0.5f, v = z * 0.5f + 0.5f;
                q.x = glm::mix(-0.5f + in(0) * h, 0.5f - in(4) * h, u) * d.size.x;
                q.z = glm::mix(-0.5f + in(8) * h, 0.5f - in(12) * h, v) * d.size.z;
            }
            pts.push_back(toJolt(q));
        };
        for (float y : {-1.0f, 1.0f}) {
            if (d.shape == ShapeKind::Box) for (float x : {-1.0f, 1.0f}) for (float z : {-1.0f, 1.0f}) put(x, y, z);
            else for (int i = 0; i < 16; ++i) put(std::cos(0.392699f * static_cast<float>(i)), y, std::sin(0.392699f * static_cast<float>(i)));
        }
        ConvexHullShapeSettings s(pts, std::min(0.02f, std::min({d.size.x, d.size.y, d.size.z}) * 0.1f));
        if (auto r = s.Create(); !r.HasError()) return mark(r.Get());
    }
    return mark(makeShape(d.shape, d.size));
}
ObjectId tagged(const Shape* s, const SubShapeID& sub) {
    const uint64 t = s->GetSubShapeUserData(sub);
    return t ? static_cast<ObjectId>(t - 1) : kNoObject;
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

std::vector<BarPiece> barPieces(glm::vec3 size, glm::vec2 bend) {
    const int L = size.x >= size.y && size.x >= size.z ? 0 : size.y >= size.z ? 1 : 2;
    const float angle = glm::length(bend), len = size[L];
    glm::vec3 along(0), side(0);
    along[L] = 1;
    side[(L + 1) % 3] = bend.x;
    side[(L + 2) % 3] = bend.y;
    side = angle > 0 ? side / angle : side;
    constexpr int n = 6;                                     // the middle pieces turn, the ends stay straight
    const glm::vec3 axis = glm::cross(along, side);
    std::vector<BarPiece> out;
    glm::vec3 at(0), mid(0);
    for (int i = 0; i < n; ++i) {
        const float t = std::clamp((static_cast<float>(i) - 0.5f) / static_cast<float>(n - 2), 0.0f, 1.0f);
        const glm::quat q = angle > 0 ? glm::angleAxis((t - 0.5f) * angle, axis) : glm::quat(1, 0, 0, 0);
        const glm::vec3 d = q * along * (len / n);
        glm::vec3 s = size;
        s[L] = len / n * 1.02f;
        out.push_back({{at + d * 0.5f, q}, s});
        mid += at + d * 0.5f;
        at += d;
    }
    for (BarPiece& p : out) p.at.pos -= mid / static_cast<float>(n);
    return out;
}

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
    case ShapeKind::Cell: case ShapeKind::Land: break;
    }
    return 0;
}

// Notes every hard contact. The physics engine calls this from several threads at once.
class Physics::Listener final : public ContactListener {
public:
    explicit Listener(const std::vector<Object>& objects) : objects_(objects) {}
    void OnContactAdded(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& s) override { note(a, b, m, 0.7f); belt(a, b, m, s); }
    void OnContactPersisted(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& s) override { note(a, b, m, 1.5f); belt(a, b, m, s); }
    std::vector<Impact> take() {
        std::lock_guard g(lock_);
        // Threads finish in any order. Sorting keeps the results the same every time.
        std::sort(list_.begin(), list_.end(), [](const Impact& x, const Impact& y) {
            return std::tie(x.a, x.b, x.point.x, x.point.y, x.point.z) < std::tie(y.a, y.b, y.point.x, y.point.y, y.point.z);
        });
        return std::exchange(list_, {});
    }
    std::vector<Rest> takeRests() {
        std::lock_guard g(lock_);
        return std::exchange(rests_, {});
    }

private:
    void belt(const Body& a, const Body& b, const ContactManifold& m, ContactSettings& s) const {
        const ObjectId x = tagged(a.GetShape(), m.mSubShapeID1), y = tagged(b.GetShape(), m.mSubShapeID2);
        const glm::vec3 u = x == kNoObject ? glm::vec3(0) : objects_[x].desc.belt, v = y == kNoObject ? glm::vec3(0) : objects_[y].desc.belt;
        if (u != v) s.mRelativeLinearSurfaceVelocity = toJolt(v - u);
        // Rubble hardly slows a vehicle, or a heap of bricks would hold up a truck.
        if (a.GetUserData() == kUnstoppable && b.IsDynamic()) s.mInvMassScale1 = s.mInvInertiaScale1 = 0.15f;
        if (b.GetUserData() == kUnstoppable && a.IsDynamic()) s.mInvMassScale2 = s.mInvInertiaScale2 = 0.15f;
    }
    void note(const Body& a, const Body& b, const ContactManifold& m, float least) {
        const RVec3 p = m.GetWorldSpaceContactPointOn1(0);
        const Vec3 n = m.mWorldSpaceNormal;
        if (a.IsStatic() != b.IsStatic() && std::abs(n.GetY()) > 0.5f) {
            const ObjectId on = a.IsStatic() ? tagged(a.GetShape(), m.mSubShapeID1) : tagged(b.GetShape(), m.mSubShapeID2);
            if (on != kNoObject && objects_[on].desc.structural) {
                std::lock_guard g(lock_);
                rests_.push_back({a.IsStatic() ? b.GetID() : a.GetID(), on});
            }
        }
        const float speed = (a.GetPointVelocity(p) - b.GetPointVelocity(p)).Dot(n);
        if (speed < least) return;
        auto give = [&](const Body& k) {
            if (!k.IsDynamic()) return 0.0f;
            const Vec3 t = (p - k.GetCenterOfMassPosition()).Cross(n);
            return k.GetMotionProperties()->GetInverseMass() + t.Dot(k.GetInverseInertia().Multiply3x3(t));
        };
        const float inv = give(a) + give(b);
        if (inv <= 0) return;
        Impact i{tagged(a.GetShape(), m.mSubShapeID1), tagged(b.GetShape(), m.mSubShapeID2), a.GetID(), b.GetID(), toGlm(p), toGlm(n), speed, 1 / inv,
                 toGlm(a.GetLinearVelocity()), toGlm(b.GetLinearVelocity()), toGlm(a.GetAngularVelocity()), toGlm(b.GetAngularVelocity())};
        std::lock_guard g(lock_);
        list_.push_back(i);
    }
    std::mutex lock_;
    std::vector<Impact> list_;
    std::vector<Rest> rests_;
    const std::vector<Object>& objects_;
};
std::vector<Physics::Rest> Physics::takeRests() { return listener_->takeRests(); }
void Physics::discard(ObjectId id) {
    objects_[id].alive = false;
    touched_.push_back(id);
    limbo_.push_back(id);
}
std::vector<Impact> Physics::takeImpacts() { return listener_->take(); }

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
    temp_ = std::make_unique<TempAllocatorImpl>(48 * 1024 * 1024);
    jobs_ = std::make_unique<JobSystemSingleThreaded>(cMaxPhysicsJobs);   // web pages like this one get a single thread
    system_.Init(kMaxBodies, 0, 24000, 12000, bpLayers_, *bpFilter_, pairs_);
    JPH::PhysicsSettings ps = system_.GetPhysicsSettings();
    ps.mPenetrationSlop = 0.004f;
    ps.mSpeculativeContactDistance = 0.01f;
    ps.mNumVelocitySteps = 5;                                // enough for rubble; whole objects ask for more below
    ps.mNumPositionSteps = 2;
    ps.mPointVelocitySleepThreshold = 0.07f;
    ps.mTimeBeforeSleep = 0.4f;
    system_.SetPhysicsSettings(ps);
    listener_ = std::make_unique<Listener>(objects_);
    system_.SetContactListener(listener_.get());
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

    const ObjectId id = addLoose(d, nullptr);
    regroup({{{id}, d.dynamic}});
    if (!objects_[id].alive) return kNoObject;
    objects_[id].spawned = spawned;
    if (spawned) spawnOrder_.push_back(id);
    return id;
}

ObjectId Physics::addLoose(const ObjectDesc& d, const Object* from) {
    const Object parent = from ? *from : Object{};           // a copy, because the list below may move
    ObjectId id;
    if (!free_.empty()) { id = free_.back(); free_.pop_back(); }
    else { id = static_cast<ObjectId>(objects_.size()); objects_.emplace_back(); }
    Object o;
    o.desc = d;
    o.prev = o.curr = d.at;
    o.alive = true;
    if (from) { o.body = parent.body; o.debris = true; }     // remembers the body whose speed it takes over
    const float volume = d.shape == ShapeKind::Cell ? cellMesh(d.cell).volume * d.size.x * d.size.y * d.size.z : shapeVolume(d.shape, d.size);
    o.mass = d.dynamic || d.structural ? material(d.mat).density * volume * d.fill : 0;
    objects_[id] = o;
    touched_.push_back(id);
    spots_.resize(objects_.size());
    const glm::vec3 e = d.size;
    spots_[id] = {d.at.pos, std::max({e.x, e.y, e.z}), std::max(std::min(e.x, e.y), std::min(std::max(e.x, e.y), e.z))};
    return id;
}

std::vector<ObjectId> Physics::bodyMembers(ObjectId id) const {
    if (id >= objects_.size() || !objects_[id].alive) return {};
    if (!objects_[id].shared) return {id};
    const auto it = shared_.find(objects_[id].body.GetIndexAndSequenceNumber());
    return it != shared_.end() ? it->second : std::vector<ObjectId>{id};
}

float Physics::bodyMass(ObjectId id) const {
    float m = 0;
    for (ObjectId k : bodyMembers(id)) m += objects_[k].mass;
    return std::max(m, 0.01f);
}

void Physics::regroup(const std::vector<Group>& groups) {
    BodyInterface& bi = bodies();
    struct Motion { Vec3 v = Vec3::sZero(), w = Vec3::sZero(); RVec3 com = RVec3::sZero(); };
    std::unordered_map<uint32_t, Motion> was;
    std::vector<BodyID> old;
    for (const Group& g : groups)
        for (ObjectId id : g.members) {
            const BodyID b = objects_[id].body;
            if (b.IsInvalid() || was.count(b.GetIndexAndSequenceNumber()) || !bi.IsAdded(b)) continue;
            Motion m;
            if (bi.GetMotionType(b) == EMotionType::Dynamic) bi.GetLinearAndAngularVelocity(b, m.v, m.w);
            m.com = bi.GetCenterOfMassPosition(b);
            was[b.GetIndexAndSequenceNumber()] = m;
            old.push_back(b);
        }
    for (BodyID b : old) {
        if (bi.GetMotionType(b) == EMotionType::Static) bi.ActivateBodiesInAABox(bi.GetTransformedShape(b).GetWorldSpaceBounds(), {}, {});
        shared_.erase(b.GetIndexAndSequenceNumber());
        bi.RemoveBody(b);
        bi.DestroyBody(b);
    }
    for (const Group& g : groups) {
        if (g.members.empty()) continue;
        const Object& first = objects_[g.members[0]];
        const bool many = g.members.size() > 1;
        const Transform base = many ? Transform{first.curr.pos, {1, 0, 0, 0}} : first.curr;
        ShapeRefC shape;
        float mass = 0, friction = 0, bounce = 0, smallest = 10;
        StaticCompoundShapeSettings all;
        for (ObjectId id : g.members) {
            Object& o = objects_[id];
            o.shared = many;
            if (o.desc.dynamic != g.dynamic) touched_.push_back(id);
            o.desc.dynamic = g.dynamic;
            o.local = many ? Transform{o.curr.pos - base.pos, o.curr.rot} : Transform{};
            const Material& m = material(o.desc.mat);
            const float w = std::max(o.mass, 1e-4f);
            mass += w;
            friction += m.friction * w;
            bounce += m.restitution * w;
            const ShapeRefC s = shapeOf(o.desc, id);
            const glm::vec3 e = o.desc.shape == ShapeKind::Cell ? cellExtent(o.desc.cell) * o.desc.size : o.desc.size;
            smallest = std::min({smallest, e.x, e.y, e.z});
            if (many) all.AddShape(toJolt(o.local.pos), toJolt(o.local.rot), s);
            else shape = s;
        }
        if (many) {
            auto r = all.Create();
            if (r.HasError()) {                              // cannot be joined: let the parts go one by one
                std::vector<Group> singles;
                for (ObjectId id : g.members) singles.push_back({{id}, g.dynamic});
                regroup(singles);
                continue;
            }
            shape = r.Get();
        }
        BodyCreationSettings bc(shape, toJolt(base.pos), toJolt(base.rot), g.dynamic ? EMotionType::Dynamic : EMotionType::Static,
                                g.dynamic ? layer::Moving : layer::Static);
        bc.mFriction = friction / mass * settings_.frictionScale;
        bc.mRestitution = std::min(1.0f, bounce / mass * settings_.bounceScale);
        if (g.dynamic) {
            bc.mOverrideMassProperties = EOverrideMassProperties::CalculateInertia;
            bc.mMassPropertiesOverride.mMass = mass;
            if (!first.debris && !many) { bc.mNumVelocityStepsOverride = 14; bc.mNumPositionStepsOverride = 4; }   // or walls of small bricks topple
            bc.mLinearDamping = 0.02f;
            bc.mAngularDamping = first.debris || many ? 0.3f : 0.05f;           // rubble comes to rest, so it stops costing time
            if (!many && (first.desc.fast || (smallest < 0.3f && !first.debris))) bc.mMotionQuality = EMotionQuality::LinearCast; // thin or small: no tunnelling
        }
        const BodyID body = bi.CreateAndAddBody(bc, g.dynamic ? EActivation::Activate : EActivation::DontActivate);
        if (body.IsInvalid()) {                              // the world is full
            for (ObjectId id : g.members) { objects_[id].alive = false; touched_.push_back(id); free_.push_back(id); }
            continue;
        }
        if (g.dynamic) {
            const auto m = was.find(first.body.GetIndexAndSequenceNumber());
            if (m != was.end()) bi.SetLinearAndAngularVelocity(body, m->second.v + m->second.w.Cross(bi.GetCenterOfMassPosition(body) - m->second.com), m->second.w);
        }
        for (ObjectId id : g.members) objects_[id].body = body;
        if (owner_.size() <= body.GetIndex()) owner_.resize(body.GetIndex() + 1, kNoObject);
        owner_[body.GetIndex()] = g.members[0];
        if (many) shared_[body.GetIndexAndSequenceNumber()] = g.members;
    }
}

void Physics::reshape(ObjectId id) {
    if (get(id)) touched_.push_back(id);
    if (get(id) && !objects_[id].shared) regroup({{{id}, objects_[id].desc.dynamic}});
    else if (get(id)) regroup({{bodyMembers(id), objects_[id].desc.dynamic}});
}

namespace {
void markAs(const Shape* s, ObjectId id) { const_cast<Shape*>(s)->SetUserData(static_cast<uint64>(id) + 1); }
}
void Physics::punch(ObjectId id, const std::vector<glm::vec4>& left) {
    const Object* o = get(id);
    if (!o || o->shared) return;
    StaticCompoundShapeSettings s;
    const glm::quat back = glm::inverse(o->curr.rot);
    for (const glm::vec4& r : left) {
        const glm::vec3 half((r.z - r.x) * 0.5f, o->desc.size.y * 0.5f, (r.w - r.y) * 0.5f);
        ShapeRefC box = new BoxShape(toJolt(half), std::min(0.02f, std::min(half.x, half.z) * 0.5f));
        markAs(box, id);
        s.AddShape(toJolt(back * (glm::vec3((r.x + r.z) * 0.5f, o->curr.pos.y, (r.y + r.w) * 0.5f) - o->curr.pos)), toJolt(back), box);
    }
    if (left.empty()) {                                      // nothing stays: a crumb, far down
        ShapeRefC box = new BoxShape(Vec3(0.05f, 0.05f, 0.05f));
        markAs(box, id);
        s.AddShape(Vec3(0, -15, 0), Quat::sIdentity(), box);
    }
    if (auto r = s.Create(); !r.HasError()) bodies().SetShape(o->body, r.Get(), false, EActivation::DontActivate);
}

void Physics::skin(ObjectId id, const std::vector<glm::vec3>& triangles) {
    const Object* o = get(id);
    if (!o || o->shared) return;
    const ShapeRefC s = skinOf(triangles);
    markAs(s, id);
    bodies().SetShape(o->body, s, false, EActivation::DontActivate);
}

void Physics::patch(int key, const std::vector<glm::vec3>& triangles, ObjectId as) {
    const ShapeRefC s = skinOf(triangles);
    markAs(s, as);
    if (const auto it = patches_.find(key); it != patches_.end()) { bodies().SetShape(it->second, s, false, EActivation::DontActivate); return; }
    BodyCreationSettings bc(s, RVec3::sZero(), Quat::sIdentity(), EMotionType::Static, layer::Static);
    bc.mFriction = 0.8f * settings_.frictionScale;
    bc.mRestitution = 0.02f;
    if (const BodyID b = bodies().CreateAndAddBody(bc, EActivation::DontActivate); !b.IsInvalid()) patches_[key] = b;
}

void Physics::wake(glm::vec3 lo, glm::vec3 hi) { bodies().ActivateBodiesInAABox(AABox(toJolt(lo), toJolt(hi)), {}, {}); }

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
    if (o->shared) {
        std::vector<ObjectId> rest = bodyMembers(id);
        std::erase(rest, id);
        const bool dynamic = o->desc.dynamic;
        regroup({{rest, dynamic}});
    } else {
        bodies().RemoveBody(o->body);
        bodies().DestroyBody(o->body);
    }
    o = &objects_[id];
    o->alive = false;
    touched_.push_back(id);
    if (o->spawned) std::erase(spawnOrder_, id);
    free_.push_back(id);
}

void Physics::clear() {
    for (ObjectId i = 0; i < objects_.size(); ++i) remove(i);
    for (auto& [key, b] : patches_) { bodies().RemoveBody(b); bodies().DestroyBody(b); }
    patches_.clear();
    dug = nullptr;
    objects_.clear();
    touched_.clear();
    ++era_;
    spots_.clear();
    movers_.clear();
    owner_.clear();
    shared_.clear();
    limbo_.clear();
    listener_->take();
    listener_->takeRests();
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
    ropes_.push_back({id, anchor, length});
    ropeJoints_.push_back(c);
}

void Physics::untie(ObjectId id) {
    for (size_t i = 0; i < ropes_.size();) {
        if (ropes_[i].object != id) { ++i; continue; }
        system_.RemoveConstraint(ropeJoints_[i]);
        ropes_.erase(ropes_.begin() + static_cast<long>(i));
        ropeJoints_.erase(ropeJoints_.begin() + static_cast<long>(i));
    }
    if (Object* o = get(id)) bodies().ActivateBody(o->body);
}

void Physics::moveAnchor(ObjectId id, glm::vec3 anchor) {
    for (size_t i = 0; i < ropes_.size(); ++i) {
        if (ropes_[i].object != id || ropes_[i].anchor == anchor) continue;
        const float length = ropes_[i].length;
        system_.RemoveConstraint(ropeJoints_[i]);
        ropes_.erase(ropes_.begin() + static_cast<long>(i));
        ropeJoints_.erase(ropeJoints_.begin() + static_cast<long>(i));
        tie(id, anchor, length);
        bodies().ActivateBody(objects_[id].body);
        return;
    }
}

void Physics::move(ObjectId id, glm::vec3 to) {
    Object* o = get(id);
    if (!o || o->shared || o->desc.dynamic) return;
    o->curr.pos = spots_[id].pos = to;
    movers_.push_back(id);
    bodies().SetPosition(o->body, toJolt(to), EActivation::DontActivate);
    bodies().ActivateBodiesInAABox(bodies().GetTransformedShape(o->body).GetWorldSpaceBounds(), {}, {});
}

void Physics::pose(ObjectId id, const Transform& to) {
    Object* o = get(id);
    if (!o || o->shared || o->desc.dynamic) return;
    o->curr = to;
    spots_[id].pos = to.pos;
    movers_.push_back(id);
    bodies().SetPositionAndRotation(o->body, toJolt(to.pos), toJolt(to.rot), EActivation::DontActivate);
}

void Physics::setBelt(ObjectId id, glm::vec3 speed) {
    Object* o = get(id);
    if (!o) return;
    o->desc.belt = speed;
    AABox box = bodies().GetTransformedShape(o->body).GetWorldSpaceBounds();
    box.ExpandBy(Vec3::sReplicate(0.2f));
    bodies().ActivateBodiesInAABox(box, {}, {});
}

void Physics::loosen(ObjectId id) {
    Object* o = get(id);
    if (!o || o->desc.dynamic || o->shared) return;
    if (o->mass <= 0) o->mass = material(o->desc.mat).density * shapeVolume(o->desc.shape, o->desc.size) * o->desc.fill;
    regroup({{{id}, true}});
}

void Physics::settle(bool asleep) {
    for (const Object& o : objects_) {
        if (!o.alive || !o.desc.dynamic) continue;
        if (asleep) bodies().DeactivateBody(o.body);
        else bodies().ActivateBody(o.body);
    }
}

void Physics::step() {
    for (ObjectId i : movers_) if (Object* o = get(i)) o->prev = o->curr;
    movers_.clear();
    free_.insert(free_.end(), limbo_.begin(), limbo_.end());
    limbo_.clear();
    system_.Update(kStep, 1, temp_.get(), jobs_.get());
    BodyInterface& bi = bodies();
    // Thousands of parts stand still. Only the bodies that are awake are looked at.
    BodyIDVector awake;
    system_.GetActiveBodies(EBodyType::RigidBody, awake);
    for (BodyID b : awake) {
        if (b.GetIndex() >= owner_.size()) continue;         // not an object: the frame of a vehicle, say
        const ObjectId first = owner_[b.GetIndex()];
        if (first >= objects_.size() || objects_[first].body != b) continue;
        if (const auto all = shared_.find(b.GetIndexAndSequenceNumber()); all != shared_.end()) movers_.insert(movers_.end(), all->second.begin(), all->second.end());
        else movers_.push_back(first);
    }
    std::sort(movers_.begin(), movers_.end());
    moving_ = 0;
    for (size_t k = 0; k < movers_.size(); ++k) {
        const ObjectId i = movers_[k];
        Object& o = objects_[i];
        if (!o.alive || !o.desc.dynamic || !bi.IsActive(o.body)) continue;
        ++moving_;
        RVec3 p; Quat q;
        bi.GetPositionAndRotation(o.body, p, q);
        const Transform t{toGlm(p), toGlm(q)};
        // Rubble that only sways or creeps is slowed a little, so the whole heap can go to sleep.
        if ((o.debris || o.shared) && (!o.shared || owner_[o.body.GetIndex()] == i)) {
            Vec3 v, w;
            bi.GetLinearAndAngularVelocity(o.body, v, w);
            if (v.LengthSq() < 1 && w.LengthSq() < 2) bi.SetLinearAndAngularVelocity(o.body, v * 0.97f, w * 0.97f);
        }
        o.curr = o.shared ? Transform{t.pos + t.rot * o.local.pos, t.rot * o.local.rot} : t;
        // The hills are thin skins. What has slipped through one comes up again.
        const bool cave = land::cave(o.curr.pos);              // the halls below the rock
        const std::optional<float> hole = dug && !cave ? dug({o.curr.pos.x, o.curr.pos.z}) : std::nullopt;
        if (!cave) {
            const float ground = hole ? *hole : land::height({o.curr.pos.x, o.curr.pos.z});
            if (ground != 0 && o.curr.pos.y < ground - 0.25f && !o.shared) {
                const float up = ground + 0.05f + 0.5f * std::min({o.desc.size.x, o.desc.size.y, o.desc.size.z});
                bi.SetPosition(o.body, bi.GetPosition(o.body) + Vec3(0, up - o.curr.pos.y, 0), EActivation::Activate);
                bi.SetLinearVelocity(o.body, bi.GetLinearVelocity(o.body) * 0.3f);
                o.curr.pos.y = up;
            }
        }
        spots_[i].pos = o.curr.pos;
        if (o.curr.pos.y < -30.0f && !o.shared && !o.pinned) remove(i); // fell out of the world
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
    BodyLockRead lock(system_.GetBodyLockInterface(), r.mBodyID);
    if (lock.Succeeded()) h.object = tagged(lock.GetBody().GetShape(), r.mSubShapeID2);
    return h;
}

std::optional<Probe> Physics::probe(glm::vec3 from, glm::vec3 dir, float maxDist, ObjectId own) const {
    RRayCast ray(toJolt(from), toJolt(dir * maxDist));
    RayCastResult r;
    const IgnoreSingleBodyFilter others(own < objects_.size() ? objects_[own].body : BodyID());
    if (!system_.GetNarrowPhaseQuery().CastRay(ray, r, {}, IgnorePlayer(), others)) return std::nullopt;
    Probe h;
    h.distance = r.mFraction * maxDist;
    h.point = from + dir * h.distance;
    h.normal = -dir;
    BodyLockRead lock(system_.GetBodyLockInterface(), r.mBodyID);
    if (lock.Succeeded()) {
        h.object = tagged(lock.GetBody().GetShape(), r.mSubShapeID2);
        if (r.mFraction > 0) h.normal = toGlm(lock.GetBody().GetWorldSpaceSurfaceNormal(r.mSubShapeID2, toJolt(h.point)));
    }
    return h;
}

std::vector<std::pair<ObjectId, glm::vec3>> Physics::inside(glm::vec3 middle, glm::vec3 half, glm::quat rot, ObjectId own) const {
    const BoxShape box(toJolt(half), 0.01f);
    box.SetEmbedded();
    AllHitCollisionCollector<CollideShapeCollector> all;
    const IgnoreSingleBodyFilter others(own < objects_.size() ? objects_[own].body : BodyID());
    system_.GetNarrowPhaseQuery().CollideShape(&box, Vec3::sReplicate(1), RMat44::sRotationTranslation(toJolt(rot), toJolt(middle)), CollideShapeSettings(), RVec3::sZero(), all, {}, IgnorePlayer(), others);
    std::vector<std::pair<ObjectId, glm::vec3>> found;
    for (const CollideShapeResult& r : all.mHits) {
        BodyLockRead lock(system_.GetBodyLockInterface(), r.mBodyID2);
        if (!lock.Succeeded()) continue;
        const ObjectId id = tagged(lock.GetBody().GetShape(), r.mSubShapeID2);
        if (id != kNoObject && std::none_of(found.begin(), found.end(), [&](auto& f) { return f.first == id; })) found.push_back({id, toGlm(r.mContactPointOn2)});
    }
    return found;
}

std::vector<RayHit> Physics::raycastAll(glm::vec3 from, glm::vec3 dir, float maxDist) const {
    RRayCast ray(toJolt(from), toJolt(dir * maxDist));
    AllHitCollisionCollector<CastRayCollector> all;
    system_.GetNarrowPhaseQuery().CastRay(ray, RayCastSettings(), all, {}, IgnorePlayer());
    all.Sort();
    std::vector<RayHit> hits;
    for (const RayCastResult& r : all.mHits) {
        BodyLockRead lock(system_.GetBodyLockInterface(), r.mBodyID);
        if (!lock.Succeeded()) continue;
        const ObjectId id = tagged(lock.GetBody().GetShape(), r.mSubShapeID2);
        if (id == kNoObject || std::any_of(hits.begin(), hits.end(), [&](const RayHit& h) { return h.object == id; })) continue;
        hits.push_back({id, from + dir * (r.mFraction * maxDist), r.mFraction * maxDist});
    }
    return hits;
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
