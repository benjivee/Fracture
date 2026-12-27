#include "destruction/destruction.h"
#include "destruction/patterns.h"
#include <Jolt/Physics/Body/BodyLock.h>
#include <Jolt/Physics/Body/BodyLockMulti.h>
#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string_view>

namespace fr {
namespace {
glm::vec3 extentOf(const Object& o) { return o.desc.shape == ShapeKind::Cell ? cellExtent(o.desc.cell) * o.desc.size : o.desc.size; }
glm::vec3 nearestOn(const Object& o, glm::vec3 p) {
    const glm::vec3 h = extentOf(o) * 0.5f;
    return o.curr.pos + o.curr.rot * glm::clamp(glm::inverse(o.curr.rot) * (p - o.curr.pos), -h, h);
}
int longest(glm::vec3 s) { return s.x >= s.y && s.x >= s.z ? 0 : s.y >= s.z ? 1 : 2; }
float solidVolume(const Object& o) { return o.mass / material(o.desc.mat).density; }
bool isBar(const Object& o) {
    if (o.desc.shape != ShapeKind::Box) return false;
    const glm::vec3 s = o.desc.size;
    const int l = longest(s);
    return s[l] > 4 * std::max(s[(l + 1) % 3], s[(l + 2) % 3]);
}
glm::vec3 worldHalf(const ObjectDesc& d) { return glm::abs(d.at.rot * glm::vec3(d.size.x * 0.5f, 0, 0)) + glm::abs(d.at.rot * glm::vec3(0, d.size.y * 0.5f, 0)) + glm::abs(d.at.rot * glm::vec3(0, 0, d.size.z * 0.5f)); }
glm::vec3 worldHalf(const Object& o) { ObjectDesc d; d.size = o.desc.size; d.at = o.curr; return worldHalf(d); }
glm::vec3 safeDir(glm::vec3 v, glm::vec3 other = {0, 1, 0}) { const float l = glm::length(v); return l > 1e-5f ? v / l : other; }
} // namespace

Grip gripFor(const ObjectDesc& a, const ObjectDesc& b, int above) {
    const bool stacked = above != 0;
    using M = MaterialId;
    const auto either = [&](M m) { return a.mat == m || b.mat == m; };
    const auto sheet = [](const ObjectDesc& d) { return d.mat == M::Steel && !d.profile && std::min({d.size.x, d.size.y, d.size.z}) < 0.1f; };
    const auto hung = [](const ObjectDesc& d) { return d.hung || d.surface == static_cast<int>(Surface::Punched) || d.surface == static_cast<int>(Surface::Curtain); };
    if (hung(a) || hung(b)) return grip::Hung;
    if (either(M::Glass)) return grip::Putty;
    if (sheet(a) || sheet(b)) return grip::Screwed;
    if (either(M::Wood) || either(M::Plastic) || either(M::Rubber)) return grip::Nailed;
    if (a.mat == M::Brick && b.mat == M::Brick) return grip::Mortar;
    if (either(M::Brick)) {                                                      // a wall filling a steel frame only leans on it
        const bool under = (a.mat == M::Brick ? b : a).mat == M::Steel && (a.mat == M::Brick) == (above < 0);
        return stacked && !under ? grip::Mortar : grip::Tie;
    }
    if (a.mat == M::Steel && b.mat == M::Steel) return grip::Bolted;
    if (either(M::Steel)) return stacked && std::max(a.size.x, a.size.z) > 1 && std::max(b.size.x, b.size.z) > 1 ? grip::Studs : grip::Bolted;
    if (!stacked && a.size.y < 0.3f && b.size.y < 0.3f) return grip::Seam;       // two floor slabs, side by side
    return grip::Cast;
}

// ---------------------------------------------------------------- parts and joints

void Destruction::clear() {
    for (Hinge& h : hinges_) if (h.joint) physics_.system().RemoveConstraint(h.joint);
    hinges_.clear();
    parts_.clear(); freeParts_.clear(); joints_.clear(); freeJoints_.clear(); partOf_.clear();
    torn_.clear(); debris_.clear(); resting_.clear(); puffs_.clear(); squashed_.clear(); noises_.clear();
    nuclear_.clear();
    fronts_.clear();
    shocks_.clear();
    boomed_ = 0;
    sites_.assign(1, {}); plans_.clear(); planJoints_.clear(); fuses_.clear();
    turn_ = 0;
    rng_.seed(7);
    dirty_ = false;
    standing_ = tick_ = 0;
}

int Destruction::site(std::string name, glm::vec3 centre, bool small) {
    if (sites_.back().planned) sites_.emplace_back();
    sites_.back().name = std::move(name);
    sites_.back().centre = centre;
    sites_.back().small = small;
    sites_.back().host = -1;
    return static_cast<int>(sites_.size()) - 1;
}

int Destruction::newPart(ObjectId id, bool standing, int site, int plan) {
    int p;
    if (!freeParts_.empty()) { p = freeParts_.back(); freeParts_.pop_back(); }
    else { p = static_cast<int>(parts_.size()); parts_.emplace_back(); }
    parts_[size_t(p)] = Part{};
    parts_[size_t(p)].object = id;
    parts_[size_t(p)].standing = standing;
    parts_[size_t(p)].site = site;
    sites_[size_t(site)].first = std::min(sites_[size_t(site)].first, size_t(p));
    parts_[size_t(p)].plan = plan;
    if (id >= partOf_.size()) partOf_.resize(id + 64, -1);
    partOf_[id] = p;
    if (standing) { ++standing_; ++sites_[size_t(site)].standing; }
    return p;
}

void Destruction::dropPart(int p) {
    Part& k = parts_[size_t(p)];
    while (!k.joints.empty()) breakJoint(k.joints.back(), false);
    if (k.standing) { --standing_; --sites_[size_t(k.site)].standing; }
    if (k.object < partOf_.size() && partOf_[k.object] == p) partOf_[k.object] = -1;
    k = Part{};
    k.standing = false;
    freeParts_.push_back(p);
}

int Destruction::newJoint(Joint j) {
    int i;
    if (!freeJoints_.empty()) { i = freeJoints_.back(); freeJoints_.pop_back(); }
    else { i = static_cast<int>(joints_.size()); joints_.emplace_back(); }
    j.alive = true;
    joints_[size_t(i)] = j;
    parts_[size_t(j.a)].joints.push_back(i);
    parts_[size_t(j.b)].joints.push_back(i);
    return i;
}

void Destruction::breakJoint(int i, bool overload) {
    Joint& j = joints_[size_t(i)];
    if (!j.alive) return;
    j.alive = false;
    if (j.plan >= 0) planJoints_[size_t(j.plan)].live = -1;
    Part &A = parts_[size_t(j.a)], &B = parts_[size_t(j.b)];
    std::erase(A.joints, i);
    std::erase(B.joints, i);
    if (A.standing || B.standing) { dirty_ = true; touch(j.a); touch(j.b); }
    if (!A.standing) torn_.push_back(A.object);
    if (!B.standing) torn_.push_back(B.object);
    const Object *a = physics_.get(A.object), *b = physics_.get(B.object);
    if (overload && a && b) {
        const glm::vec3 at = a->curr.pos + a->curr.rot * j.at;
        noise(Noise::Knock, at, a->desc.mat == MaterialId::Glass ? b->desc.mat : a->desc.mat, 6000 * j.w * j.h);
        if (j.g.ductile && hinges_.size() < 200)
            hinges_.push_back({A.object, B.object, j.at, glm::inverse(b->curr.rot) * (at - b->curr.pos), j.g.cut * 1.0e6f * j.w * j.h, nullptr});
        else puff(at, {0, -0.3f, 0}, 0.25f + 0.3f * std::sqrt(j.w * j.h), 3, a->desc.mat == MaterialId::Steel ? b->desc.mat : a->desc.mat);
    }
    freeJoints_.push_back(i);
}

ObjectId Destruction::part(ObjectDesc d, bool anchored, bool rooted) {
    d.dynamic = false;
    d.structural = true;
    const ObjectId id = physics_.add(d);
    if (id == kNoObject) return id;
    const int at = static_cast<int>(sites_.size()) - 1, p = newPart(id, true, at, static_cast<int>(plans_.size()));
    parts_[size_t(p)].anchored = anchored || rooted;
    parts_[size_t(p)].rooted = rooted;
    plans_.push_back({d, anchored || rooted, rooted, at, id, {}});
    Site& s = sites_[size_t(at)];
    ++s.planned;
    const glm::vec3 h = worldHalf(d);
    s.lo = glm::min(s.lo, glm::vec2(d.at.pos.x - h.x, d.at.pos.z - h.z));
    s.hi = glm::max(s.hi, glm::vec2(d.at.pos.x + h.x, d.at.pos.z + h.z));
    dirty_ = true;
    touch(p);
    return id;
}

bool Destruction::join(ObjectId ia, ObjectId ib, const Grip& g, float reach) {
    const Object *a = physics_.get(ia), *b = physics_.get(ib);
    if (!a || !b || partOf(ia) < 0 || partOf(ib) < 0) return false;
    // Work in the frame of a. When b is not square to it, the box around b counts.
    const glm::quat inv = glm::inverse(a->curr.rot);
    const glm::vec3 d = inv * (b->curr.pos - a->curr.pos), ha = a->desc.size * 0.5f;
    const glm::mat3 turn = glm::mat3_cast(inv * b->curr.rot);
    const glm::vec3 hb = (glm::abs(turn[0]) * b->desc.size.x + glm::abs(turn[1]) * b->desc.size.y + glm::abs(turn[2]) * b->desc.size.z) * 0.5f;
    int axis = -1;
    for (int k = 0; k < 3; ++k) if (std::abs(std::abs(d[k]) - ha[k] - hb[k]) <= reach) axis = k;
    if (axis < 0) return false;
    glm::vec3 lo = glm::max(-ha, d - hb), hi = glm::min(ha, d + hb);
    const int u = (axis + 1) % 3, v = (axis + 2) % 3;
    if (hi[u] - lo[u] < 0.01f || hi[v] - lo[v] < 0.01f) return false;
    Joint j;
    j.a = partOf(ia);
    j.b = partOf(ib);
    j.at = (lo + hi) * 0.5f;
    j.at[axis] = std::copysign(ha[axis], d[axis]);
    j.n = j.u = glm::vec3(0);
    j.n[axis] = std::copysign(1.0f, d[axis]);
    j.u[u] = 1;
    j.w = hi[u] - lo[u];
    j.h = hi[v] - lo[v];
    j.g = g;
    j.modulus = std::min(strength(a->desc.mat).stiffness, strength(b->desc.mat).stiffness);
    // Remember it, so that repairs can put it back.
    const int pa = parts_[size_t(j.a)].plan, pb = parts_[size_t(j.b)].plan;
    if (pa >= 0 && pb >= 0) {
        for (int k : plans_[size_t(pa)].joints) if (planJoints_[size_t(k)].a == pb || planJoints_[size_t(k)].b == pb) j.plan = k;
        if (j.plan < 0) {
            j.plan = static_cast<int>(planJoints_.size());
            planJoints_.push_back({pa, pb, g, reach, -1});
            plans_[size_t(pa)].joints.push_back(j.plan);
            plans_[size_t(pb)].joints.push_back(j.plan);
        }
    }
    const int made = newJoint(j);
    if (j.plan >= 0) planJoints_[size_t(j.plan)].live = made;
    dirty_ = true;
    touch(j.a);
    return true;
}

int Destruction::joinTouching(ObjectId id, bool sameSite, const Grip* steel) {
    const int p = partOf(id);
    if (p < 0) return 0;
    const ObjectDesc d = physics_.get(id)->desc;
    const glm::vec3 h = worldHalf(d);
    int n = 0;
    for (size_t q = sameSite ? sites_[size_t(parts_[size_t(p)].site)].first : 0; q < parts_.size(); ++q) {
        if (sameSite && parts_[q].site != parts_[size_t(p)].site) continue;
        const Object* o = static_cast<int>(q) == p || parts_[q].object == kNoObject || !parts_[q].standing ? nullptr : physics_.get(parts_[q].object);
        if (!o || o->desc.shape == ShapeKind::Cell || o->desc.bend != glm::vec2(0)) continue;
        const glm::vec3 gap = glm::abs(o->curr.pos - d.at.pos) - h - worldHalf(o->desc);
        if (std::max({gap.x, gap.y, gap.z}) > 0.03f) continue;
        n += join(id, parts_[q].object, steel && strength(o->desc.mat).breaks == Breaks::Bends ? *steel : gripFor(d, o->desc, gap.y <= -0.03f ? 0 : d.at.pos.y > o->curr.pos.y ? 1 : -1));
    }
    return n;
}

// ---------------------------------------------------------------- building and repairing during play

bool Destruction::fits(const ObjectDesc& d) const {
    const glm::vec3 h = worldHalf(d);
    for (const Part& k : parts_) {
        const Object* o = k.object == kNoObject || !k.standing ? nullptr : physics_.get(k.object);
        if (!o) continue;
        const glm::vec3 e = o->desc.shape == ShapeKind::Cell ? extentOf(*o) * 0.4f : worldHalf(o->desc), gap = glm::abs(o->curr.pos - d.at.pos) - h - e;
        if (std::max({gap.x, gap.y, gap.z}) < -0.04f) return false;
    }
    return true;
}
bool Destruction::touches(const ObjectDesc& d) const {
    const glm::vec3 h = worldHalf(d);
    for (const Part& k : parts_) {
        const Object* o = k.object == kNoObject || !k.standing ? nullptr : physics_.get(k.object);
        if (!o || o->desc.shape == ShapeKind::Cell) continue;
        glm::vec3 gap = glm::abs(o->curr.pos - d.at.pos) - h - worldHalf(o->desc);
        std::sort(&gap.x, &gap.x + 3);
        if (std::abs(gap.z) <= 0.03f && gap.y < -0.02f) return true;
    }
    return false;
}

void Destruction::merge(int into, int from) {
    if (into == from) return;
    for (Part& k : parts_) if (k.site == from) k.site = into;
    for (PlanPart& k : plans_) if (k.site == from) k.site = into;
    Site &a = sites_[size_t(into)], &b = sites_[size_t(from)];
    a.planned += b.planned;
    a.standing += b.standing;
    a.lo = glm::min(a.lo, b.lo);
    a.hi = glm::max(a.hi, b.hi);
    a.first = std::min(a.first, b.first);
    a.changed = true;
    b = Site{};
}

ObjectId Destruction::build(const ObjectDesc& d, bool onGround) {
    const glm::vec3 h = worldHalf(d);
    const int s = site("Your building", d.at.pos);
    if (onGround) {                                          // a concrete footing, let into the ground
        ObjectDesc f;
        f.name = "Footing";
        f.size = {h.x * 2 + 0.10f, 0.4f, h.z * 2 + 0.10f};
        f.at.pos = d.at.pos - glm::vec3(0, h.y + 0.2f, 0);
        part(f, true);
    }
    const ObjectId id = part(d);
    if (id == kNoObject) return id;
    joinTouching(id);
    std::set<int> others;
    for (int j : parts_[size_t(partOf(id))].joints) { others.insert(parts_[size_t(joints_[size_t(j)].a)].site); others.insert(parts_[size_t(joints_[size_t(j)].b)].site); }
    others.erase(s);
    if (!others.empty()) {                                   // it now belongs to what it is fixed to
        const int into = *others.begin();
        others.insert(s);
        others.erase(into);
        for (int o : others) merge(into, o);
    }
    release();
    splitBodies();
    return id;
}

bool Destruction::whole(int i) const {
    const PlanPart& k = plans_[size_t(i)];
    const int p = partOf(k.live);
    if (p < 0 || parts_[size_t(p)].plan != i || !parts_[size_t(p)].standing) return false;
    const Object& o = physics_.objects()[k.live];
    return o.alive && o.desc.shape == k.desc.shape && o.desc.bend == glm::vec2(0);
}

int Destruction::missing(int s) const {
    int n = 0;
    for (size_t i = 0; i < plans_.size(); ++i) if (plans_[i].site == s && !whole(static_cast<int>(i))) ++n;
    return n;
}

void Destruction::raze(int s, float share) {
    float top = 0;
    std::vector<std::pair<float, ObjectId>> all;
    for (const PlanPart& k : plans_) if (k.site == s && !k.anchored) { all.push_back({k.desc.at.pos.y + worldHalf(k.desc).y, k.live}); top = std::max(top, all.back().first); }
    std::sort(all.begin(), all.end(), std::greater<>());                   // from the top down, so that nothing is left hanging
    for (auto& [y, id] : all) if (y > top * share && physics_.get(id)) remove(id);
    release();
    splitBodies();
}
std::vector<int> Destruction::missing() const {
    std::vector<int> n(sites_.size(), 0);
    for (size_t i = 0; i < plans_.size(); ++i) if (plans_[i].site >= 0) n[size_t(plans_[i].site)] += !whole(static_cast<int>(i));
    return n;
}
int Destruction::siteOf(ObjectId id) const { const int p = partOf(id); return p >= 0 ? parts_[size_t(p)].site : -1; }

int Destruction::siteNear(glm::vec3 at, float reach) const {
    int best = -1;
    for (const PlanPart& k : plans_) {
        const glm::vec3 gap = glm::max(glm::abs(k.desc.at.pos - at) - worldHalf(k.desc), glm::vec3(0));
        if (const float d = glm::length(gap); d < reach) { reach = d; best = k.site; }
    }
    return best;
}

// Rubble where a part has to go is used up, and so is a little of what lies around.
void Destruction::clearSpace(const ObjectDesc& d) {
    const glm::vec3 h = worldHalf(d);
    std::vector<ObjectId> gone;
    std::vector<std::pair<float, ObjectId>> around;
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const Object& o = physics_.objects()[i];
        if (!o.alive || !o.desc.dynamic || !(o.debris || o.desc.structural)) continue;
        const glm::vec3 gap = glm::abs(o.curr.pos - d.at.pos) - h;
        if (std::max({gap.x, gap.y, gap.z}) < 0.12f) gone.push_back(i);
        else if (o.debris && !o.shared) if (const float f = glm::distance(o.curr.pos, d.at.pos); f < 9) around.push_back({f, i});
    }
    std::sort(around.begin(), around.end());
    for (size_t i = 0; i < around.size() && i < 5; ++i) gone.push_back(around[i].second);
    for (ObjectId id : gone) remove(id);
}

// Heavy pieces of a fallen building can end up on the floors of the new one, which would break under them once the props are gone.
void Destruction::clearLeftovers(int s) {
    const Site& site = sites_[size_t(s)];
    std::vector<ObjectId> gone;
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const Object& o = physics_.objects()[i];
        if (!o.alive || !o.desc.dynamic || o.mass < 800 || o.curr.pos.y < 3 || !(o.debris || (o.desc.structural && (partOf(i) < 0 || siteOf(i) == s)))) continue;
        if (o.curr.pos.x > site.lo.x && o.curr.pos.x < site.hi.x && o.curr.pos.z > site.lo.y && o.curr.pos.z < site.hi.y) gone.push_back(i);
    }
    for (ObjectId id : gone) remove(id);
}

bool Destruction::repair(int s, glm::vec3 at, float reach) {
    if (s < 0) return false;
    straighten(s);
    sites_[size_t(s)].warned = false;
    sites_[size_t(s)].hold = 45;
    // Parts were planned from the ground up, so the lowest number that something can hold comes first.
    int pick = -1, joint = -1;
    for (int wide = 0; wide < 2 && pick < 0; ++wide)
        for (size_t i = 0; i < plans_.size() && pick < 0; ++i) {
            const PlanPart& k = plans_[i];
            if (k.site != s) continue;
            const glm::vec3 gap = glm::max(glm::abs(k.desc.at.pos - at) - worldHalf(k.desc), glm::vec3(0));
            if (!wide && glm::length(gap) > reach) continue;
            const bool ok = whole(static_cast<int>(i));
            if (ok && physics_.objects()[k.live].damage > 0) pick = static_cast<int>(i);
            bool held = k.anchored;
            for (int j : k.joints) {
                const PlanJoint& q = planJoints_[size_t(j)];
                if (!whole(q.a == static_cast<int>(i) ? q.b : q.a)) continue;
                held = true;
                if (ok && q.live < 0) { pick = static_cast<int>(i); joint = j; }
            }
            if (!ok && held) pick = static_cast<int>(i);
        }
    if (pick < 0) { clearLeftovers(s); return false; }
    bool renew = !whole(pick);
    if (!renew) {
        physics_.get(plans_[size_t(pick)].live)->damage = 0;
        if (joint >= 0) {
            const PlanJoint q = planJoints_[size_t(joint)];
            if (!join(plans_[size_t(q.a)].live, plans_[size_t(q.b)].live, q.g, q.reach)) {
                // One of the two has slipped out of its place. Without a new one there, this would go on forever.
                auto off = [&](int i) { return glm::distance(physics_.get(plans_[size_t(i)].live)->curr.pos, plans_[size_t(i)].desc.at.pos); };
                pick = off(q.a) > off(q.b) ? q.a : q.b;
                renew = true;
            }
        }
    }
    const PlanPart k = plans_[size_t(pick)];
    if (renew) {
        std::vector<ObjectId> old;
        for (const Part& p : parts_) if (p.object != kNoObject && p.plan == pick) old.push_back(p.object);
        for (ObjectId id : old) remove(id);
        clearSpace(k.desc);
        ObjectDesc d = k.desc;
        d.dynamic = false;
        d.structural = true;
        const ObjectId id = physics_.add(d);
        if (id == kNoObject) return false;
        Part& made = parts_[size_t(newPart(id, true, k.site, pick))];
        made.anchored = k.anchored;
        made.rooted = k.rooted;
        plans_[size_t(pick)].live = id;
        for (int j : k.joints) {
            const PlanJoint q = planJoints_[size_t(j)];
            if (whole(q.a) && whole(q.b)) join(plans_[size_t(q.a)].live, plans_[size_t(q.b)].live, q.g, q.reach);
        }
    }
    dirty_ = true;
    sites_[size_t(s)].changed = true;
    puff(k.desc.at.pos, {0, 0.2f, 0}, 0.25f, 2, k.desc.mat);
    release();
    splitBodies();
    return true;
}

// ---------------------------------------------------------------- load solving

void Destruction::buildFrame(Site& site, int index) {
    Frame& frame_ = site.frame;
    std::vector<int>&frameParts_ = site.frameParts, &frameJoints_ = site.frameJoints;
    frame_.nodes.clear(); frame_.joints.clear();
    frameParts_.clear(); frameJoints_.clear();
    std::vector<int> node(parts_.size(), -1);
    const double g = physics_.settings().gravity;
    for (size_t p = 0; p < parts_.size(); ++p) {
        const Part& k = parts_[p];
        const Object* o = k.object == kNoObject || !k.standing || k.site != index ? nullptr : physics_.get(k.object);
        if (!o) continue;
        node[p] = static_cast<int>(frame_.nodes.size());
        frameParts_.push_back(static_cast<int>(p));
        frame_.nodes.push_back({glm::dvec3(place(k).pos), k.anchored ? glm::dvec3(0) : glm::dvec3(o->mass * g * site.sway.x, -(o->mass * g + k.extra), o->mass * g * site.sway.y), k.anchored});
    }
    for (size_t i = 0; i < joints_.size(); ++i) {
        const Joint& j = joints_[i];
        if (!j.alive || node[size_t(j.a)] < 0 || node[size_t(j.b)] < 0) continue;
        const Transform &a = place(parts_[size_t(j.a)]), &b = place(parts_[size_t(j.b)]);
        FrameJoint f;
        f.a = node[size_t(j.a)];
        f.b = node[size_t(j.b)];
        f.at = glm::dvec3(a.pos + a.rot * j.at);
        f.n = glm::dvec3(a.rot * j.n);
        f.u = glm::dvec3(a.rot * j.u);
        f.v = glm::cross(f.n, f.u);
        const double reach = std::max(0.25, std::abs(glm::dot(f.at - glm::dvec3(a.pos), f.n)) + std::abs(glm::dot(f.at - glm::dvec3(b.pos), f.n)));
        const double area = j.w * j.h, k = j.modulus * 1e9 * j.g.stiff * area / reach;
        f.pull = k;
        f.slide = 0.4 * k;
        f.bendU = k * j.h * j.h / 12;
        f.bendV = k * j.w * j.w / 12;
        f.twist = 0.4 * (f.bendU + f.bendV);
        frame_.joints.push_back(f);
        frameJoints_.push_back(static_cast<int>(i));
    }
    frame_.prepare();
}

// How much of its strength a joint is using.
float Destruction::jointUse(const Joint& j, const FrameJoint& f) const {
    const double area = j.w * j.h * 1e6, su = j.w * j.h * j.h / 6 * 1e6, sv = j.h * j.w * j.w / 6 * 1e6;   // MPa from N and N m
    const double along = f.force.x > 0 ? f.force.x / area / j.g.pull : -f.force.x / area / j.g.push;
    double bend = (std::abs(f.moment.y) / su + std::abs(f.moment.z) / sv) / j.g.bend;
    // Weight pressing a joint together keeps it closed against bending.
    if (f.force.x < 0) bend = std::max(0.0, bend + f.force.x / area / j.g.bend);
    const double slide = std::hypot(f.force.y, f.force.z) / area, twist = std::abs(f.moment.x) / (0.2 * j.w * j.h * std::min(j.w, j.h) * 1e6);
    const double grab = f.force.x < 0 ? 0.6 * -f.force.x / area : 0;                                      // friction helps
    return static_cast<float>(std::max(along + bend, std::max(0.0, slide - grab) / j.g.cut + twist / j.g.cut));
}

// Compares every joint and part with its strength. Breaks the worst ones. True if anything gave way.
bool Destruction::judge(Site& site, bool breakThings) {
    Frame& frame_ = site.frame;
    const std::vector<int>&frameParts_ = site.frameParts, &frameJoints_ = site.frameJoints;
    float& worst_ = site.worst;
    frame_.readForces();
    for (int p : frameParts_) parts_[size_t(p)].use = 0;
    std::vector<std::pair<float, int>> over;
    worst_ = 0;
    for (size_t i = 0; i < frameJoints_.size(); ++i) {
        const float use = jointUse(joints_[size_t(frameJoints_[i])], frame_.joints[i]);
        worst_ = std::max(worst_, use);
        for (int e : {frame_.joints[i].a, frame_.joints[i].b}) { float& u = parts_[size_t(frameParts_[size_t(e)])].use; u = std::max(u, use); }
        if (use > 1) over.push_back({use, frameJoints_[i]});
    }
    struct Bad { float use; ObjectId id; glm::vec3 at; bool buckled; };
    std::vector<Bad> bad;
    for (size_t n = 0; n < frameParts_.size(); ++n) {
        const Part& k = parts_[size_t(frameParts_[n])];
        const Object& o = *physics_.get(k.object);
        if (k.anchored || o.desc.shape != ShapeKind::Box) continue;
        const Strength& st = strength(o.desc.mat);
        const Transform& home = place(k);
        const glm::vec3 s = o.desc.size;
        const int L = longest(s);
        // Bending across the middle: add up everything that acts on one half.
        for (int axis = 0; axis < 3; ++axis) {
            const int t = s[(axis + 1) % 3] < s[(axis + 2) % 3] ? (axis + 1) % 3 : (axis + 2) % 3, w = 3 - axis - t;
            if (s[axis] < 3 * s[t]) continue;
            glm::vec3 e(0);
            e[axis] = 1;
            const glm::dvec3 dir(home.rot * e);
            glm::dvec3 m = glm::cross(dir * (0.25 * s[axis]), glm::dvec3(0, -0.5 * (o.mass * gravity_ + k.extra), 0));
            for (int fi : frame_.links(n)) {
                const FrameJoint& f = frame_.joints[size_t(fi)];
                const glm::dvec3 r = f.at - glm::dvec3(home.pos);
                if (glm::dot(r, dir) <= 0.02) continue;
                const double sign = f.b == static_cast<int>(n) ? -1 : 1;
                m += sign * (glm::cross(r, f.n * f.force.x + f.u * f.force.y + f.v * f.force.z) + f.n * f.moment.x + f.u * f.moment.y + f.v * f.moment.z);
            }
            m -= dir * glm::dot(m, dir);
            // Bending the thin way and bending the deep way each meet their own resistance.
            glm::vec3 et(0), ew(0);
            et[t] = ew[w] = 1;
            const double full = o.desc.fill * std::max(0.4, 1 - 1.5 * static_cast<double>(glm::length(o.desc.bend))) * (o.desc.profile ? 2.0 : 1.0) * st.bending * 1e6 * s[t] * s[w] / 6;
            const float use = static_cast<float>((std::abs(glm::dot(m, glm::dvec3(home.rot * ew))) / s[t] + std::abs(glm::dot(m, glm::dvec3(home.rot * et))) / s[w]) / full);
            worst_ = std::max(worst_, use);
            parts_[size_t(frameParts_[n])].use = std::max(k.use, use);
            if (use > 1) bad.push_back({use, k.object, o.curr.pos, false});
        }
        // Buckling: a slender column gives way sideways long before it is crushed.
        glm::vec3 e(0);
        e[L] = 1;
        const glm::vec3 up = home.rot * e;
        if (std::abs(up.y) > 0.8f && s[L] > 5 * std::min(s[(L + 1) % 3], s[(L + 2) % 3])) {
            double push = 0;
            bool braced = false;
            for (int fi : frame_.links(n)) {
                const FrameJoint& f = frame_.joints[size_t(fi)];
                const bool isA = f.a == static_cast<int>(n);
                const double y = f.at.y - home.pos.y;
                if (y < 0.3 * s[L]) continue;
                const int other = parts_[size_t(frameParts_[size_t(isA ? f.b : f.a)])].object == kNoObject ? -1 : (isA ? f.b : f.a);
                if (other >= 0) {
                    const glm::vec3 z = physics_.get(parts_[size_t(frameParts_[size_t(other)])].object)->desc.size;
                    braced = braced || std::max(z.x, z.z) > 1.5f;                                          // a beam or floor holds the top
                }
                push += std::abs(glm::dot(f.n * f.force.x + f.u * f.force.y + f.v * f.force.z, glm::dvec3(0, 1, 0)));
            }
            const double t = std::min(s[(L + 1) % 3], s[(L + 2) % 3]), w = std::max(s[(L + 1) % 3], s[(L + 2) % 3]);
            const double span = s[L] * (braced ? 1.0 : 2.0), limit = 9.8696 * st.stiffness * 1e9 * w * t * t * t / 12 * o.desc.fill / (span * span);
            const float use = static_cast<float>(push / limit);
            worst_ = std::max(worst_, use);
            parts_[size_t(frameParts_[n])].use = std::max(k.use, use);
            if (use > 1) bad.push_back({use, k.object, o.curr.pos, true});
        }
    }
    if (!breakThings) return false;
    if (over.empty() && bad.empty()) { if (tick_ > site.failing) site.warned = false; return false; }
    // Nothing big snaps without a warning. It groans, dust trickles out of the joints, and it leans and sags until it lets go.
    if (!site.small && site.high > 2.5f && !site.warned && site.sway == glm::vec2(0)) {      // not while an earthquake shakes it
        const float use = std::max(over.empty() ? 0 : std::max_element(over.begin(), over.end())->first, bad.empty() ? 0 : std::max_element(bad.begin(), bad.end(), [](auto& x, auto& y) { return x.use < y.use; })->use);
        site.groan = static_cast<int>(std::clamp(26.0f + 1.1f * site.high, 26.0f, 90.0f) / std::clamp(use, 1.0f, 3.0f));
        site.warned = true;
        // What is hopelessly overloaded lets go in any case, also when a window falls out meanwhile and everything has to be worked out anew.
        site.doomed.clear();
        for (auto& [u, j] : over) if (u > 3) site.doomed.push_back({j, parts_[size_t(joints_[size_t(j)].a)].object, parts_[size_t(joints_[size_t(j)].b)].object});
        for (const Bad& b : bad) if (b.use > 3) site.doomed.push_back({-1, b.id, kNoObject});
        for (size_t i = 0; i < over.size() && i < 14; ++i) {
            const Joint& j = joints_[size_t(over[i * over.size() / std::min<size_t>(14, over.size())].second)];
            const Object& a = *physics_.get(parts_[size_t(j.a)].object);
            const glm::vec3 at = a.curr.pos + a.curr.rot * j.at;
            puff(at, {0, -0.4f, 0}, 0.3f, 4, a.desc.mat == MaterialId::Steel || a.desc.mat == MaterialId::Glass ? MaterialId::Concrete : a.desc.mat);
            if (i < 3) noise(Noise::Bend, at, MaterialId::Steel, 60000);
        }
        return false;
    }
    site.failing = tick_ + 150;
    std::sort(over.begin(), over.end(), [](auto& x, auto& y) { return x.first != y.first ? x.first > y.first : x.second < y.second; });
    std::sort(bad.begin(), bad.end(), [](auto& x, auto& y) { return x.use != y.use ? x.use > y.use : x.id < y.id; });
    const float top = std::max(over.empty() ? 0 : over[0].first, bad.empty() ? 0 : bad[0].use);
    // Worst first, together with any that are nearly as bad. The rest get another chance once the load has moved.
    int count = 0;
    for (auto& [use, j] : over) if (use > 3 || (use >= 0.7f * top && count++ < 12)) breakJoint(j, true);
    count = 0;
    for (const Bad& b : bad) {
        if (b.use < 0.8f * top && b.use < 3) break;
        const Object* o = physics_.get(b.id);
        if (!o) continue;
        const bool steel = strength(o->desc.mat).breaks == Breaks::Bends;
        if (count == 0 && steel && isBar(*o) && !site.small && b.use < 2.5f && glm::length(o->desc.bend) < 0.30f) {
            sag(b.id, 0.13f);                                // steel gives slowly: it hangs through further and further before it lets go
            site.groan = 9;
            return false;
        }
        if (steel) {
            bend(b.id, 40000, {0, -1, 0});
            std::vector<int> js = parts_[size_t(partOf(b.id))].joints;
            for (int k : js) if (physics_.get(b.id)) breakJoint(k, true);
        } else shatter(b.id, b.at, 0.3f, {0, -1, 0}, 0);
        if (++count >= (b.use < 3 ? 1 : top < 8 ? 6 : 60)) break;           // hopelessly overloaded: many at once
    }
    site.changed = true;
    return true;
}

void Destruction::giveWay(Site& s) {
    int shattered = 0;
    const std::vector<Site::Doomed> list = std::move(s.doomed);
    for (const Site::Doomed& d : list) {
        if (d.joint >= 0) {
            const Joint& j = joints_[size_t(d.joint)];
            if (j.alive && parts_[size_t(j.a)].object == d.a && parts_[size_t(j.b)].object == d.b) breakJoint(d.joint, true);
        } else if (const Object* o = physics_.get(d.a); o && isStanding(d.a) && ++shattered < 60) {
            if (strength(o->desc.mat).breaks == Breaks::Bends) {
                bend(d.a, 40000, {0, -1, 0});
                for (std::vector<int> js = partOf(d.a) < 0 ? std::vector<int>{} : parts_[size_t(partOf(d.a))].joints; int j : js) breakJoint(j, true);
            } else shatter(d.a, o->curr.pos, 0.3f, {0, -1, 0}, 0);
        }
    }
    s.failing = tick_ + 150;
}

void Destruction::settle() {
    gravity_ = physics_.settings().gravity;
    dirty_ = true;
    release();
    for (size_t i = 0; i < sites_.size(); ++i) {
        Site& s = sites_[i];
        s.changed = false;
        buildFrame(s, static_cast<int>(i));
        s.balanced = s.frame.solve();
        judge(s, false);
        for (Part& k : parts_) if (k.site == static_cast<int>(i)) k.known = false;
        lean(s);
    }
}

// Every building is balanced on its own. The work is spread over several steps, so no frame stalls.
void Destruction::sway(int site, glm::vec2 share) {
    Site& s = sites_[size_t(site)];
    if (s.sway == share || s.changed || !s.balanced) return;
    s.sway = share;
    s.changed = true;
}
void Destruction::still() {
    for (Site& s : sites_) if (s.sway != glm::vec2(0)) { s.sway = glm::vec2(0); s.changed = true; }
}

void Destruction::loads() {
    if (gravity_ != physics_.settings().gravity) { gravity_ = physics_.settings().gravity; for (Site& s : sites_) s.changed = true; }
    for (Site& s : sites_) if (s.hold > 0 && --s.hold == 0) s.changed = true;
    for (Site& s : sites_) {
        if (s.groan <= 0 || --s.groan > 0) continue;
        if (s.hold == 0 && !s.changed && s.balanced && !s.frame.nodes.empty()) judge(s, true);        // nothing new since it was worked out: it lets go now
        else {
            s.changed = true;
            if (s.hold == 0 && !s.doomed.empty()) giveWay(s);
        }
        s.doomed.clear();
    }
    for (size_t n = 0; n < sites_.size(); ++n) {
        const size_t i = (turn_ + n) % sites_.size();
        Site& s = sites_[i];
        if (s.changed) {
            buildFrame(s, static_cast<int>(i));
            s.changed = false;
            s.balanced = false;
        }
        if (s.balanced) continue;
        turn_ = i;                                           // carry on with this one next time
        if (!s.frame.nodes.empty() && !s.frame.solve(s.frame.nodes.size() > 900 ? kSolveWork * 5 / 2 : kSolveWork)) return;
        s.balanced = true;
        turn_ = i + 1;
        if (!s.frame.nodes.empty()) {
            if (s.hold == 0) lean(s);
            judge(s, s.hold == 0 && s.groan == 0);
        }
        return;
    }
}

float Destruction::worstLoad() const {
    float w = 0;
    for (const Site& s : sites_) w = std::max(w, s.worst);
    return w;
}
glm::dvec3 Destruction::groundReaction() const {
    glm::dvec3 r(0);
    for (const Site& s : sites_) r += s.frame.groundReaction();
    return r;
}
bool Destruction::busy() const {
    return std::any_of(sites_.begin(), sites_.end(), [](const Site& s) { return s.changed || !s.balanced; });
}

double Destruction::standingWeight() const {
    double w = 0;
    for (const Part& k : parts_) if (k.standing && !k.anchored && k.object != kNoObject) w += physics_.objects()[k.object].mass * gravity_ + k.extra;
    return w;
}
int Destruction::joined() const { return static_cast<int>(std::count_if(joints_.begin(), joints_.end(), [](const Joint& j) { return j.alive; })); }

// ---------------------------------------------------------------- letting go

std::vector<std::vector<ObjectId>> Destruction::connected(const std::vector<ObjectId>& ids) const {
    std::vector<std::vector<ObjectId>> out;
    std::set<ObjectId> left(ids.begin(), ids.end());
    while (!left.empty()) {
        std::vector<ObjectId> group{*left.begin()};
        left.erase(left.begin());
        for (size_t i = 0; i < group.size(); ++i) {
            const int p = partOf(group[i]);
            if (p < 0) continue;
            for (int j : parts_[size_t(p)].joints) {
                const Joint& k = joints_[size_t(j)];
                const ObjectId other = parts_[size_t(k.a == p ? k.b : k.a)].object;
                if (left.erase(other)) group.push_back(other);
            }
        }
        out.push_back(std::move(group));
    }
    return out;
}

// All body changes go through here, because the physics engine must not lose a body that a hinge still holds.
void Destruction::regroup(const std::vector<Physics::Group>& groups) {
    std::set<ObjectId> touched;
    for (auto& g : groups) touched.insert(g.members.begin(), g.members.end());
    for (Hinge& h : hinges_)
        if (h.joint && (touched.count(h.a) || touched.count(h.b))) { physics_.system().RemoveConstraint(h.joint); h.joint = nullptr; }
    physics_.regroup(groups);
}

// An object that nothing is attached to any more. Rubble counts toward the limit on loose pieces.
void Destruction::freed(ObjectId id) {
    if (const int p = partOf(id); p >= 0) dropPart(p);
    const Object* o = physics_.get(id);
    if (o && (o->debris || o->desc.mat == MaterialId::Brick) && std::find(debris_.begin(), debris_.end(), id) == debris_.end()) {
        physics_.get(id)->debris = true;
        debris_.push_back(id);
    }
}

void Destruction::release() {
    if (!dirty_) return;
    dirty_ = false;
    std::vector<char> held(parts_.size(), 0);
    std::vector<int> queue;
    for (size_t p = 0; p < parts_.size(); ++p) if (parts_[p].anchored && parts_[p].object != kNoObject) { held[p] = 1; queue.push_back(static_cast<int>(p)); }
    for (size_t i = 0; i < queue.size(); ++i)
        for (int j : parts_[size_t(queue[i])].joints) {
            const Joint& k = joints_[size_t(j)];
            const int o = k.a == queue[i] ? k.b : k.a;
            if (!held[size_t(o)] && parts_[size_t(o)].standing) { held[size_t(o)] = 1; queue.push_back(o); }
        }
    std::vector<ObjectId> loose;
    for (size_t p = 0; p < parts_.size(); ++p)
        if (parts_[p].object != kNoObject && parts_[p].standing && !held[p]) { loose.push_back(parts_[p].object); parts_[p].standing = false; --standing_; --sites_[size_t(parts_[p].site)].standing; touch(static_cast<int>(p)); }
    if (loose.empty()) return;
    std::vector<Physics::Group> groups;
    for (auto& g : connected(loose)) groups.push_back({g, true});
    regroup(groups);
    for (auto& g : groups)
        if (g.members.size() == 1) freed(g.members[0]);
}

void Destruction::uproot(int part) {
    if (!parts_[size_t(part)].anchored) return;
    parts_[size_t(part)].anchored = false;
    dirty_ = true;
    touch(part);
}

void Destruction::letGo(int site) {
    for (Part& k : parts_) if (k.site == site && k.anchored) k.anchored = false;
    dirty_ = true;
}

void Destruction::undermine(const std::function<float(glm::vec2)>& deep, const std::function<float(glm::vec2)>& surface, glm::vec2 middle, float reach) {
    bool any = false;
    std::vector<ObjectId> tall;                              // the feet of lamps, posts and masts
    for (Part& k : parts_) {
        if (!k.anchored || k.object == kNoObject) continue;
        const Object* o = physics_.get(k.object);
        if (!o) continue;
        const glm::vec2 at(o->curr.pos.x, o->curr.pos.z);
        const glm::vec3 half = extentOf(*o) * 0.5f;
        if (std::max(half.x, half.z) > 1.4f || std::abs(at.x - middle.x) > reach || std::abs(at.y - middle.y) > reach || o->curr.pos.y - half.y > 0.3f) continue;
        // It holds on until most of what is in the ground hangs free.
        const float buried = std::max(0.0f, surface(at) - (o->curr.pos.y - half.y));
        if (deep(at) > -0.75f * buried - 0.04f) continue;
        k.anchored = false;
        touch(static_cast<int>(&k - parts_.data()));
        tall.push_back(k.object);
        any = true;
    }
    if (!any) return;
    dirty_ = true;
    release();
    splitBodies();
    // They lean over the hole and fall, where a perfectly straight one would come down on its foot and stay standing for a while.
    std::set<uint32_t> pushed;
    for (ObjectId id : tall) {
        const Object* o = physics_.get(id);
        if (!o || isStanding(id) || !pushed.insert(o->body.GetIndexAndSequenceNumber()).second) continue;
        float high = 0;
        for (ObjectId m : physics_.bodyMembers(id)) if (const Object* t = physics_.get(m)) if (const glm::vec3 e = extentOf(*t); e.y > 4 * std::max(e.x, e.z)) high = std::max(high, t->curr.pos.y + e.y * 0.5f - o->curr.pos.y);
        if (high < 1.5f) continue;
        const glm::vec2 to = middle - glm::vec2(o->curr.pos.x, o->curr.pos.z);
        const glm::vec3 way = glm::length(to) > 0.05f ? glm::normalize(glm::vec3(to.x, 0, to.y)) : glm::vec3(1, 0, 0), turn = 0.5f * glm::cross(glm::vec3(0, 1, 0), way), v = glm::cross(turn, glm::vec3(0, high * 0.5f, 0));
        physics_.bodies().AddLinearAndAngularVelocity(o->body, {v.x, v.y, v.z}, {turn.x, turn.y, turn.z});
    }
}

void Destruction::splitBodies() {
    if (torn_.empty()) return;
    std::vector<Physics::Group> groups;
    std::set<ObjectId> seen;
    for (ObjectId id : std::exchange(torn_, {})) {
        if (!physics_.get(id) || seen.count(id) || isStanding(id)) continue;
        const std::vector<ObjectId> all = physics_.bodyMembers(id);
        seen.insert(all.begin(), all.end());
        auto sets = connected(all);
        if (sets.size() < 2) continue;
        for (auto& s : sets) groups.push_back({s, true});
    }
    if (groups.empty()) return;
    regroup(groups);
    for (auto& g : groups)
        if (g.members.size() == 1) freed(g.members[0]);
    torn_.clear();
}

// ---------------------------------------------------------------- breaking

float Destruction::capacity(const Object& o) const {
    return std::max(8.0f, strength(o.desc.mat).toughness * std::min(solidVolume(o), 0.12f)) / std::max(energyScale, 0.01f);
}
float Destruction::wear(ObjectId id) const { return wear(physics_.objects()[id]); }
float Destruction::wear(const Object& o) const {
    if (o.damage <= 0) return 0;
    if (o.desc.armour > 0) return std::min(1.0f, o.damage / o.desc.armour);
    return std::clamp(o.damage / capacity(o), 0.0f, 1.0f);
}

// Cuts an object into pieces that fill the same space.
std::vector<Destruction::Piece> Destruction::cutUp(const Object& o, uint32_t seed) const {
    std::vector<Piece> out;
    ObjectDesc base = o.desc;
    base.dynamic = true;
    base.structural = false;
    base.profile = false;
    base.bend = {0, 0};
    const Transform T = o.curr;
    auto boxPiece = [&](glm::vec3 at, glm::vec3 size, const char* name) {
        Piece p;
        p.desc = base;
        p.desc.name = name;
        p.desc.shape = ShapeKind::Box;
        p.desc.size = size;
        p.desc.fill = 1;
        p.desc.at = {T.pos + T.rot * at, T.rot};
        out.push_back(std::move(p));
    };
    if (std::string_view(o.desc.name) == "Crate" && o.desc.shape == ShapeKind::Box) {
        // A crate comes apart into its boards.
        const float s = o.desc.size.x, t = std::max(0.02f, o.desc.fill * s / 6.0f);
        for (int axis = 0; axis < 3; ++axis)
            for (float side : {-1.0f, 1.0f})
                for (float half : {-1.0f, 1.0f}) {
                    glm::vec3 at(0), size(s * 0.96f - 2 * t);
                    at[axis] = side * (s * 0.5f - t * 0.5f);
                    size[axis] = t * 0.96f;
                    const int along = (axis + 1) % 3, across = (axis + 2) % 3;
                    at[across] = half * size[across] * 0.25f;
                    size[across] *= 0.49f;
                    size[along] = s * 0.98f - 2 * t;
                    boxPiece(at, size, "Board");
                }
        return out;
    }
    if (o.desc.mat == MaterialId::Brick && o.desc.shape == ShapeKind::Box && o.desc.size.x * o.desc.size.y * o.desc.size.z > 0.006f) {
        // Brickwork comes apart along its joints, into clumps of bricks.
        const glm::vec3 s = o.desc.size;
        // Two courses high and a brick and a half long: single bricks would be too many to simulate.
        glm::ivec3 k = glm::max(glm::ivec3(1), glm::ivec3(glm::round(s / glm::vec3(s.x > 0.2f ? 0.31f : 0.11f, 0.165f, s.z > 0.2f ? 0.31f : 0.11f))));
        while (k.x * k.y * k.z > 24) k = glm::max(k * 3 / 4, glm::ivec3(1));
        const glm::vec3 b = s / glm::vec3(k);
        for (int y = 0; y < k.y; ++y) for (int z = 0; z < k.z; ++z) for (int x = 0; x < k.x; ++x) {
            const int i = static_cast<int>(out.size());
            boxPiece(-s * 0.5f + b * (glm::vec3(x, y, z) + 0.5f), b * 0.985f, "Brick");
            auto face = [&](int other, int axis) {
                const glm::vec3 c = -s * 0.5f + b * (glm::vec3(x, y, z) + 0.5f);
                std::vector<glm::vec3> poly;
                const int u = (axis + 1) % 3, v = (axis + 2) % 3;
                for (auto [su, sv] : {std::pair{-.5f, -.5f}, {.5f, -.5f}, {.5f, .5f}, {-.5f, .5f}}) {
                    glm::vec3 q = c;
                    q[axis] -= b[axis] * 0.5f;
                    q[u] += su * b[u];
                    q[v] += sv * b[v];
                    poly.push_back(T.pos + T.rot * q);
                }
                out[size_t(i)].touching.push_back({other, poly});
            };
            if (x) face(i - 1, 0);
            if (y) face(i - k.x * k.z, 1);
            if (z) face(i - k.x, 2);
        }
        return out;
    }
    Cut cut;
    if (o.desc.shape != ShapeKind::Cell) cut = chooseCut(o.desc.mat, o.desc.shape, o.desc.size, seed);
    else if (const Pattern* own = cellMesh(o.desc.cell).pieces) { cut.pattern = own; cut.size = o.desc.size; }
    else cut = chooseCut(o.desc.mat, ShapeKind::Cell, extentOf(o) * 0.70f, seed, true);
    for (const Cell& c : cut.pattern->cells) {
        Piece p;
        p.desc = base;
        p.desc.name = "Fragment";
        p.desc.shape = ShapeKind::Cell;
        p.desc.cell = c.mesh;
        p.desc.size = cut.size;
        p.desc.at.rot = glm::normalize(T.rot * cut.turn);
        p.desc.at.pos = T.pos + p.desc.at.rot * (c.center * cut.size);
        const int i = static_cast<int>(out.size());
        for (const auto& nb : c.neighbours)
            if (nb.cell < i) {
                std::vector<glm::vec3> poly;
                for (glm::vec3 q : nb.polygon) poly.push_back(T.pos + p.desc.at.rot * (q * cut.size));
                p.touching.push_back({nb.cell, std::move(poly)});
            }
        out.push_back(std::move(p));
    }
    return out;
}

void Destruction::shatter(ObjectId id, glm::vec3 at, float radius, glm::vec3 dir, float push) {
    const Object* now = physics_.get(id);
    if (!now) return;
    const Object o = *now;                                   // a copy: the list moves while pieces are added
    const int p = partOf(id);
    const bool rooted = p >= 0 && parts_[size_t(p)].rooted && parts_[size_t(p)].anchored;
    const bool attached = p >= 0 && (rooted || !parts_[size_t(p)].joints.empty());
    const bool wasStanding = p >= 0 && parts_[size_t(p)].standing;
    const Strength& st = strength(o.desc.mat);
    const glm::vec3 e = extentOf(o);
    const float biggest = std::max({e.x, e.y, e.z});
    dir = safeDir(dir, {0, -1, 0});

    std::vector<Piece> pieces;
    const bool crumbs = o.desc.shape == ShapeKind::Cell && (biggest < 0.42f || st.breaks != Breaks::Chunks);
    if (!crumbs) pieces = cutUp(o, rng_());
    const glm::vec3 dust = dir * std::min(push, 6.0f) * 0.25f;
    puff(o.curr.pos, dust, std::clamp(biggest * 0.5f, 0.2f, 1.6f), std::clamp(static_cast<int>(4 + solidVolume(o) * 60), 4, 26), o.desc.mat);
    noise(Noise::Break, o.curr.pos, o.desc.mat, solidVolume(o));

    // Many blasts at once would throw out more pieces than the physics can carry, only for tidy() to take them away again.
    // So past the limit hollow things go up in dust, and further on so do the pieces that a blow knocks out of solid ones.
    const int flying = static_cast<int>(debris_.size());
    if (!crumbs && (physics_.crowded() || (o.desc.fill < 0.5f && flying > maxDebris))) { remove(id); return; }
    const bool enough = flying > maxDebris * 3 / 2;
    if (crumbs) {                                            // already a small piece: it only comes loose
        if (biggest < 0.12f || st.breaks == Breaks::Shards) { remove(id); return; }
        physics_.get(id)->damage = 0;
        if (p >= 0) {
            for (std::vector<int> js = parts_[size_t(p)].joints; int j : js) breakJoint(j, false);
            uproot(p);
            if (wasStanding) dirty_ = true;
        }
        return;
    }

    // Which pieces stay attached? Everything beyond the reach of the blow, if the part was held by something.
    const int from = p >= 0 ? parts_[size_t(p)].site : 0, plan = p >= 0 ? parts_[size_t(p)].plan : -1;
    const bool room = pieces.size() > 1 && standing_ < 23000 && (p < 0 || sites_[size_t(from)].standing < 1100);
    std::vector<ObjectId> loose, kept;
    for (Piece& k : pieces) {
        k.id = physics_.addLoose(k.desc, &o);
        Object& q = *physics_.get(k.id);
        const bool keep = attached && room && glm::distance(nearestOn(q, at), at) > radius;
        if (!keep && enough) { physics_.discard(k.id); continue; }
        q.desc.structural = keep;
        if (keep) {
            k.part = newPart(k.id, wasStanding, from, plan);
            kept.push_back(k.id);
            // What is left of it in the ground stands on.
            if (rooted && q.curr.pos.y - extentOf(q).y * 0.5f < o.curr.pos.y - e.y * 0.5f + 0.08f) parts_[size_t(k.part)].anchored = parts_[size_t(k.part)].rooted = true;
        }
        else { loose.push_back(k.id); debris_.push_back(k.id); }
    }
    // Joints between the pieces that stay.
    for (Piece& k : pieces) {
        if (k.part < 0) continue;
        const Object& q = *physics_.get(k.id);
        for (auto& [other, poly] : k.touching) {
            const Piece& m = pieces[size_t(other)];
            if (m.part < 0) continue;
            glm::vec3 mid(0), area(0);
            for (auto& v : poly) mid += v;
            mid /= static_cast<float>(poly.size());
            for (size_t i = 0; i < poly.size(); ++i) area += glm::cross(poly[i] - mid, poly[(i + 1) % poly.size()] - mid) * 0.5f;
            const float A = glm::length(area);
            if (A < 2e-4f) continue;
            glm::vec3 n = area / A, u(0);
            if (glm::dot(n, m.desc.at.pos - k.desc.at.pos) < 0) n = -n;
            float far = 0;
            for (auto& v : poly) if (glm::distance(v, mid) > far) { far = glm::distance(v, mid); u = v - mid; }
            u = glm::normalize(u - n * glm::dot(u, n));
            const glm::quat inv = glm::inverse(q.curr.rot);
            Joint j;
            j.a = k.part;
            j.b = m.part;
            j.at = inv * (mid - q.curr.pos);
            j.n = inv * n;
            j.u = inv * u;
            j.w = std::max(0.02f, far * 1.6f);
            j.h = std::max(0.01f, A / j.w);
            j.g = o.desc.mat == MaterialId::Brick ? grip::Mortar : Grip{st.tension, st.compression, st.shear, st.bending, st.parting};
            j.modulus = st.stiffness;
            newJoint(j);
        }
    }
    // Hand the old part's joints to the pieces that touch them.
    if (attached) {
        const std::vector<int> old = parts_[size_t(p)].joints;
        for (int ji : old) {
            const Joint j = joints_[size_t(ji)];
            const Object& a = physics_.objects()[parts_[size_t(j.a)].object];
            const glm::vec3 jp = a.curr.pos + a.curr.rot * j.at, jn = a.curr.rot * j.n, ju = a.curr.rot * j.u, jv = glm::cross(jn, ju);
            const int other = j.a == p ? j.b : j.a;
            for (Piece& k : pieces) {
                if (k.part < 0) continue;
                const Object& q = *physics_.get(k.id);
                float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f;
                auto corner = [&](glm::vec3 w) {
                    const glm::vec3 d = w - jp;
                    if (std::abs(glm::dot(d, jn)) > 0.04f) return;
                    const float u = std::clamp(glm::dot(d, ju), -j.w * 0.5f, j.w * 0.5f), v = std::clamp(glm::dot(d, jv), -j.h * 0.5f, j.h * 0.5f);
                    u0 = std::min(u0, u); u1 = std::max(u1, u);
                    v0 = std::min(v0, v); v1 = std::max(v1, v);
                };
                if (q.desc.shape == ShapeKind::Cell) for (glm::vec3 c : cellMesh(q.desc.cell).points) corner(q.curr.pos + q.curr.rot * (c * q.desc.size));
                else for (int c = 0; c < 8; ++c) corner(q.curr.pos + q.curr.rot * (q.desc.size * glm::vec3(c & 1 ? .5f : -.5f, c & 2 ? .5f : -.5f, c & 4 ? .5f : -.5f)));
                if (u1 - u0 < std::min(0.02f, j.w * 0.3f) || v1 - v0 < std::min(0.01f, j.h * 0.3f)) continue;
                const glm::vec3 mid = jp + ju * (u0 + u1) * 0.5f + jv * (v0 + v1) * 0.5f;
                const glm::quat inv = glm::inverse(q.curr.rot);
                Joint m = j;
                m.a = k.part;
                m.b = other;
                m.plan = -1;
                m.at = inv * (mid - q.curr.pos);
                m.n = inv * (j.a == p ? jn : -jn);
                m.u = inv * ju;
                m.w = u1 - u0;
                m.h = v1 - v0;
                newJoint(m);
            }
        }
    }
    // New bodies. The rest of a shared body has to be rebuilt around the change.
    std::vector<Physics::Group> groups;
    for (ObjectId k : loose) groups.push_back({{k}, true});
    std::vector<ObjectId> rest = o.shared ? physics_.bodyMembers(id) : std::vector<ObjectId>{};
    std::erase(rest, id);
    if (wasStanding) for (ObjectId k : kept) groups.push_back({{k}, false});
    for (Hinge& h : hinges_)
        if (h.a == id || h.b == id) { if (h.joint) physics_.system().RemoveConstraint(h.joint); h.joint = nullptr; h.a = h.b = kNoObject; }
    if (p >= 0) dropPart(p);
    if (!wasStanding) {
        rest.insert(rest.end(), kept.begin(), kept.end());
        for (auto& g : connected(rest)) groups.push_back({g, true});
    }
    regroup(groups);
    if (physics_.get(id) && loose.empty() && kept.empty()) { physics_.remove(id); return; }
    physics_.discard(id);
    if (!wasStanding)
        for (auto& g : groups) if (g.members.size() == 1) freed(g.members[0]);

    // The blow throws the loose pieces, harder the closer they are.
    for (ObjectId k : loose) {
        const Object* q = physics_.get(k);
        if (!q) continue;
        const glm::vec3 away = safeDir(q->curr.pos - at, dir);
        const float near = 1.0f / (1.0f + 2.0f * glm::distance(q->curr.pos, at));
        const glm::vec3 v = (dir * 0.75f + away * 0.45f) * push * near * (0.7f + 0.6f * random());
        physics_.bodies().AddLinearVelocity(q->body, toJolt(v));
        const glm::vec3 spin(random() - 0.5f, random() - 0.5f, random() - 0.5f);
        physics_.bodies().SetAngularVelocity(q->body, toJolt(spin * std::min(12.0f, 1.0f + push * 1.5f)));
    }
    dirty_ = true;
    if (wasStanding) sites_[size_t(from)].changed = true;
}

// Steel keeps its bend. The energy of the blow divided by the bar's resistance gives the angle.
void Destruction::bend(ObjectId id, float energy, glm::vec3 dir) {
    Object* o = physics_.get(id);
    if (!o || !isBar(*o)) return;
    const glm::vec3 s = o->desc.size;
    const int L = longest(s), u = (L + 1) % 3, v = (L + 2) % 3;
    const float section = s[u] * s[v] * std::min(s[u], s[v]) * 0.25f * std::max(0.2f, o->desc.fill), moment = 250e6f * section;
    const float angle = (energy * energyScale - 0.02f * moment) / moment;
    if (angle < 0.01f) return;
    const glm::vec3 d = glm::inverse(o->curr.rot) * dir;
    glm::vec2 side(d[u], d[v]);
    if (glm::length(side) < 0.05f) side = {0, 1};
    glm::vec2 total = o->desc.bend + glm::normalize(side) * angle;
    if (glm::length(total) > 1.5f) total = glm::normalize(total) * 1.5f;
    o->desc.bend = total;
    noise(Noise::Bend, o->curr.pos, o->desc.mat, energy);
    std::vector<ObjectId> all = physics_.bodyMembers(id);
    regroup({{all, o->desc.dynamic}});
}

void Destruction::sag(ObjectId id, float angle) {
    const Object& o = *physics_.get(id);
    const glm::vec3 s = o.desc.size;
    const int L = longest(s), u = (L + 1) % 3, v = (L + 2) % 3;
    const float moment = 250e6f * s[u] * s[v] * std::min(s[u], s[v]) * 0.25f * std::max(0.2f, o.desc.fill);
    bend(id, (angle + 0.02f) * moment / std::max(energyScale, 0.01f), {0, -1, 0});
}

// Knocks joints loose around a blow. Nearby joints go first, until the energy is used up.
void Destruction::shock(ObjectId id, glm::vec3 at, float energy) {
    const int start = partOf(id);
    if (start < 0) return;
    energy *= energyScale;
    std::vector<std::pair<float, int>> near;
    std::set<int> seen{start};
    std::vector<int> queue{start};
    for (size_t i = 0; i < queue.size() && near.size() < 400; ++i)
        for (int j : parts_[size_t(queue[i])].joints) {
            const Joint& k = joints_[size_t(j)];
            const Object& a = physics_.objects()[parts_[size_t(k.a)].object];
            near.push_back({glm::distance(at, a.curr.pos + a.curr.rot * k.at), j});
            const int o = k.a == queue[i] ? k.b : k.a;
            if (seen.insert(o).second) queue.push_back(o);
        }
    std::sort(near.begin(), near.end());
    near.erase(std::unique(near.begin(), near.end()), near.end());
    for (auto& [d, j] : near) {
        const Joint& k = joints_[size_t(j)];
        if (!k.alive) continue;
        const float cost = k.g.parting * k.w * k.h * (1 + d);              // shaking fades with distance
        if (cost > energy) continue;
        energy -= cost;
        breakJoint(j, true);
        if (energy < 20) break;
    }
}

float Destruction::take(ObjectId id, float energy, glm::vec3 at, glm::vec3 dir, float push) {
    Object* o = physics_.get(id);
    if (!o || (!o->desc.dynamic && !o->desc.structural)) return 0;         // scenery does not break
    const int p = partOf(id);
    if (p >= 0 && parts_[size_t(p)].anchored && !parts_[size_t(p)].rooted) return 0;
    if (o->desc.armour > 0) { o->damage += energy * energyScale; return 0; }  // the garage watches this
    if (o->desc.blast > 0) {                                               // a full drum: a hard knock sets it off
        if (energy * energyScale > 2500 && std::none_of(fuses_.begin(), fuses_.end(), [&](auto& f) { return f.second == id; })) fuses_.push_back({6 + static_cast<int>(random() * 12), id});
        return 0;
    }
    switch (strength(o->desc.mat).breaks) {
    case Breaks::Squashes:
        if (o->squash == 0 && o->squashSpeed == 0) squashed_.push_back(id);
        o->squashSpeed += std::min(6.0f, 0.6f * std::sqrt(2 * energy / std::max(o->mass, 0.1f)));
        return 0;
    case Breaks::Bends:
        bend(id, energy, dir);
        if (p >= 0 && parts_[size_t(p)].rooted && (o->damage += energy) > 0.25f * capacity(*o)) uproot(p);
        if (p >= 0) shock(id, at, energy * 0.5f);
        return 0;
    default: break;
    }
    const float cap = capacity(*o);
    if (energy < 0.10f * cap) return 0;                                    // too gentle to leave a mark
    o->damage += energy;
    if (o->damage < cap) return 0;
    const float over = o->damage / cap;
    shatter(id, at, std::clamp(0.30f * std::cbrt(over), 0.30f, 2.6f), dir, push);
    return cap;
}

bool Destruction::hit(ObjectId id, glm::vec3 at, glm::vec3 dir, float energy, float push) {
    const Object* o = physics_.get(id);
    if (!o) return false;
    const MaterialId m = o->desc.mat;
    if (o->desc.dynamic) physics_.bodies().AddImpulse(o->body, toJolt(dir * std::min(energy * 0.12f, 14.0f * o->mass)), toJolt(at));
    puff(at, -dir * 1.2f, 0.12f, 4, m);
    noise(Noise::Knock, at, m, energy);
    const float used = take(id, energy, at, dir, push);
    release();
    splitBodies();
    return used > 0;
}

void Destruction::explode(glm::vec3 at, float kg, bool fuel, float dig) {
    const float size = std::cbrt(kg), reach = 9.0f * size;
    std::vector<std::pair<float, ObjectId>> near;
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const Object& o = physics_.objects()[i];
        if (!o.alive || (!o.desc.dynamic && !o.desc.structural)) continue;
        const float d = glm::distance(nearestOn(o, at), at);
        if (d < reach) near.push_back({d, i});
    }
    std::sort(near.begin(), near.end());
    // Push everything loose first, then break: pieces inherit the speed.
    std::set<uint32_t> pushed;
    auto shove = [&](const Object& o) {
        const glm::vec3 v = o.curr.pos - at;
        const float d = glm::length(v) / size;
        const glm::vec3 e = extentOf(o);
        const float face = std::max({e.x * e.y, e.y * e.z, e.x * e.z});
        return safeDir(v + glm::vec3(0, 0.15f, 0)) * std::min(16.0f, 1400.0f * size * face / std::max(o.mass, 0.2f) / (1 + 2.5f * d * d));
    };
    for (auto& [d, id] : near) {
        const Object& o = *physics_.get(id);
        if (!o.desc.dynamic) continue;
        const glm::vec3 v = shove(o);
        if (glm::length(v) < 0.4f) continue;                 // too faint to notice, so do not wake it
        if (o.shared) physics_.bodies().AddImpulse(o.body, toJolt(v * o.mass), toJolt(o.curr.pos));
        else physics_.bodies().AddLinearVelocity(o.body, toJolt(v));
    }
    for (auto& [d, id] : near) {
        const Object* o = physics_.get(id);
        if (!o) continue;
        const glm::vec3 e = extentOf(*o);
        const float face = std::min(1.0f, std::max({e.x * e.y, e.y * e.z, e.x * e.z})), q = d / (0.75f * size);
        const float energy = 70000.0f * kg * face / (1 + q * q * q);
        if (const int p = partOf(id); o->desc.sheet && p >= 0 && d < 1.3f * size) for (std::vector<int> js = parts_[size_t(p)].joints; int j : js) breakJoint(j, false);
        take(id, energy, nearestOn(*o, at), safeDir(o->curr.pos - at), std::min(14.0f, 13.0f * size / (1 + 0.6f * d * d)));
    }
    puffs_.push_back({at, {0, 1.5f, 0}, 1.6f * size, 40, MaterialId::Concrete, true});
    // The wave runs on: panes far away burst when it gets there, and loose things are knocked about.
    if (fronts_.size() < 12) {
        Front w{at, size, 0, {}, 0};
        const float wide = std::min(150.0f, 24.0f * size);
        const auto& spots = physics_.spots();
        for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
            const glm::vec3 to = spots[i].pos - at;
            const float d2 = glm::dot(to, to);
            if (d2 > wide * wide || spots[i].reach > 9) continue;
            const Object& o = physics_.objects()[i];
            if (!o.alive || o.desc.armour > 0) continue;
            const float d = std::sqrt(d2);
            if (o.desc.mat == MaterialId::Glass ? o.desc.dynamic || o.desc.structural : o.desc.dynamic && !o.shared && d > reach && d < 17 * size && o.mass < 400) w.met.push_back({d, i});
        }
        std::sort(w.met.begin(), w.met.end());
        fronts_.push_back(std::move(w));
    }
    if (blastsDone_.size() < 32) blastsDone_.push_back({at, kg, fuel, dig});
    release();
    splitBodies();
}

void Destruction::blow(const std::vector<Blow>& all, glm::vec3 from) {
    for (const Blow& b : all) {
        const Object* o = physics_.get(b.id);
        if (!o || (!o->desc.dynamic && !o->desc.structural)) continue;
        const glm::vec3 at = o->curr.pos, dir = safeDir(at - from + glm::vec3(0, 3, 0));
        if (b.gone && o->desc.armour <= 0) {
            if (b.id % 7 == 0) puff(at, dir * 3.0f, 1.4f, 6, o->desc.mat);
            if (o->desc.dynamic) physics_.bodies().ActivateBody(o->body);
            remove(b.id);
            continue;
        }
        // The big things are pushed less than the wide and light ones.
        const glm::vec3 e = extentOf(*o);
        const float face = std::max({e.x * e.y, e.y * e.z, e.x * e.z}), v = std::min(b.push, 900.0f * b.push * face / std::max(o->mass, 1.0f));
        if (o->desc.dynamic && v > 0.4f) {
            if (o->shared) physics_.bodies().AddImpulse(o->body, toJolt(dir * v * o->mass), toJolt(at));
            else physics_.bodies().AddLinearVelocity(o->body, toJolt(dir * v));
        }
        take(b.id, b.energy * std::min(1.0f, face), nearestOn(*o, from), dir, std::min(14.0f, b.push));
    }
    release();
    splitBodies();
}

bool Destruction::cut(ObjectId id, glm::vec3 at) {
    const Object* o = physics_.get(id);
    if (!o || (!o->desc.dynamic && !o->desc.structural)) return false;
    const int p = partOf(id);
    if (p >= 0 && parts_[size_t(p)].anchored && !parts_[size_t(p)].rooted) return false;
    bool done = false;
    if (o->desc.blast > 0) { take(id, 1e6f, at, {0, -1, 0}, 0); return true; }
    if (strength(o->desc.mat).breaks == Breaks::Bends) {
        // Let the bolts that already tore go too, or the beam would keep hanging from them.
        for (Hinge& h : hinges_) if ((h.a == id || h.b == id) && h.joint) h.limit = 0;
        int best = -1;
        float near = 1e9f;
        if (p >= 0) for (int j : parts_[size_t(p)].joints) {
            const Joint& k = joints_[size_t(j)];
            const Object& a = physics_.objects()[parts_[size_t(k.a)].object];
            const float d = glm::distance(at, a.curr.pos + a.curr.rot * k.at) - (k.g.ductile ? 1.0f : 0.0f);   // bolts before the floor above
            if (d < near) { near = d; best = j; }
        }
        if (best >= 0) { breakJoint(best, false); done = true; }
        else if (p >= 0 && parts_[size_t(p)].rooted) { uproot(p); done = true; }
        if (o->desc.sheet && p >= 0) for (std::vector<int> js = parts_[size_t(p)].joints; int j : js) breakJoint(j, false);
    } else if (strength(o->desc.mat).breaks != Breaks::Squashes) {
        shatter(id, at, 0.25f, {0, -1, 0}, 0.4f);
        done = true;
    }
    release();
    splitBodies();
    return done;
}

// Each joint holds against a pull along it, and against one across it. A part comes off when that is not enough.
bool Destruction::pull(ObjectId id, glm::vec3 dir, float newtons) {
    const int p = partOf(id);
    if (p < 0 || !parts_[size_t(p)].standing || (parts_[size_t(p)].anchored && !parts_[size_t(p)].rooted)) return false;
    dir = safeDir(dir);
    float hold = 0;
    for (int j : parts_[size_t(p)].joints) {
        const Joint& k = joints_[size_t(j)];
        const float along = std::abs(glm::dot(physics_.objects()[parts_[size_t(k.a)].object].curr.rot * k.n, dir));
        hold += (k.g.pull * along + k.g.cut * (1 - along)) * 0.35e6f * k.w * k.h / std::max(energyScale, 0.01f);
    }
    if (parts_[size_t(p)].rooted && parts_[size_t(p)].anchored) hold += 15000 + 25 * physics_.objects()[id].mass;
    if (newtons < hold) return false;
    uproot(p);
    for (std::vector<int> js = parts_[size_t(p)].joints; int j : js) breakJoint(j, false);
    release();
    splitBodies();
    if (const Object* o = physics_.get(id); o && o->desc.dynamic) physics_.bodies().AddLinearVelocity(o->body, toJolt(dir * std::min(4.0f, newtons * 0.03f / std::max(o->mass, 1.0f))));
    return true;
}
void Destruction::burnUp(ObjectId id) {
    const Object* o = physics_.get(id);
    if (!o) return;
    puff(o->curr.pos, {0, 1, 0}, 0.3f + 0.2f * std::cbrt(solidVolume(*o)), 5, MaterialId::Steel);
    remove(id);
    release();
    splitBodies();
}

void Destruction::erase(ObjectId id) {
    if (const int p = partOf(id); p >= 0 && (!parts_[size_t(p)].anchored || parts_[size_t(p)].rooted) && parts_[size_t(p)].plan >= 0) {
        PlanPart& k = plans_[size_t(parts_[size_t(p)].plan)];
        if (k.site >= 0 && k.live == id) { --sites_[size_t(k.site)].planned; k.site = -1; }
    }
    remove(id);
    release();
    splitBodies();
}

void Destruction::brace(ObjectId id, float times) {
    for (ObjectId m : physics_.bodyMembers(id))
        if (const int p = partOf(m); p >= 0)
            for (int j : parts_[size_t(p)].joints)
                if (joints_[size_t(j)].a == p) joints_[size_t(j)].g.parting *= times;
}

void Destruction::adopt(ObjectId id) {
    for (ObjectId m : physics_.bodyMembers(id)) {
        const int p = partOf(m);
        if (p < 0 || parts_[size_t(p)].plan < 0) continue;
        PlanPart& k = plans_[size_t(parts_[size_t(p)].plan)];
        if (k.site >= 0 && k.live == m) { --sites_[size_t(k.site)].planned; k.site = -1; }
    }
}

void Destruction::remove(ObjectId id) {
    if (!physics_.get(id)) return;
    const int p = partOf(id);
    if (p >= 0 && parts_[size_t(p)].anchored && !parts_[size_t(p)].rooted) return;
    if (p >= 0) dropPart(p);
    std::vector<ObjectId> all = physics_.bodyMembers(id);
    for (Hinge& h : hinges_)
        for (ObjectId m : all)
            if (h.a == m || h.b == m) {
                if (h.joint) physics_.system().RemoveConstraint(h.joint);
                h.joint = nullptr;
                if (h.a == id || h.b == id) h.a = h.b = kNoObject;
            }
    std::erase(debris_, id);
    physics_.remove(id);
}

// ---------------------------------------------------------------- every step

static bool powders(MaterialId m) { return m == MaterialId::Concrete || m == MaterialId::Brick || m == MaterialId::Stone; }

void Destruction::impacts() {
    const std::vector<Impact> list = physics_.takeImpacts();
    // One blow can touch many parts of two bodies at once. Count its energy once.
    std::map<std::pair<uint32_t, uint32_t>, std::vector<const Impact*>> blows;
    for (const Impact& i : list) if (i.a != kNoObject && i.b != kNoObject) blows[{i.bodyA.GetIndexAndSequenceNumber(), i.bodyB.GetIndexAndSequenceNumber()}].push_back(&i);
    int breaks = 0, clouds = 0;
    for (auto& [key, hits] : blows) {
        const Impact* top = hits[0];
        for (const Impact* h : hits) if (h->mass * h->speed * h->speed > top->mass * top->speed * top->speed) top = h;
        const float energy = 0.5f * top->mass * top->speed * top->speed;
        if (energy < 4) continue;
        const Object *A = physics_.get(top->a), *B = physics_.get(top->b);
        if (!A || !B) continue;
        const bool breakA = A->desc.dynamic || A->desc.structural, breakB = B->desc.dynamic || B->desc.structural;
        if (breakA) noise(Noise::Knock, top->point, A->desc.mat, energy);
        if (breakB) noise(Noise::Knock, top->point, B->desc.mat, energy);
        // Tonnes of concrete that come down send up a cloud, and it rolls outward.
        if (energy > 12000 && clouds < 4 && (powders(A->desc.mat) || powders(B->desc.mat))) {
            ++clouds;
            const float size = std::clamp(1.9f * std::cbrt(energy * 2e-5f), 1.8f, 5.5f), a = 6.2831853f * random();
            const MaterialId m = powders(A->desc.mat) ? A->desc.mat : B->desc.mat;
            puff(top->point, {std::cos(a) * 1.8f * size, 0.5f * size, std::sin(a) * 1.8f * size}, size, 15, m);
        }
        const float share = breakA && breakB ? 0.5f : 0.8f;
        const bool many[2] = {A->shared, B->shared};
        float used = 0;
        for (int side = 0; side < 2; ++side) {
            if (!(side ? breakB : breakA)) continue;
            std::map<ObjectId, const Impact*> struck;                      // the hardest contact on each part
            float sum = 0;
            for (const Impact* h : hits) {
                const Impact*& s = struck[side ? h->b : h->a];
                if (!s || h->speed > s->speed) s = h;
            }
            for (auto& [id, h] : struck) sum += h->speed * h->speed;
            float E = energy * share;
            if (many[side]) { shock(side ? top->b : top->a, top->point, E * 0.6f); E *= 0.4f; }
            for (auto& [id, h] : struck) {
                if (breaks > 14) break;                                    // spread a big crash over a few steps
                const float got = take(id, E * h->speed * h->speed / sum, h->point, side ? h->normal : -h->normal, std::min(6.0f, h->speed * 0.35f));
                used += got;
                breaks += got > 0;
            }
        }
        if (used <= 0) continue;
        // Whatever broke stopped only part of the blow, so the other body carries on.
        const float keep = std::sqrt(std::max(0.0f, 1 - used / energy)) * 0.95f;
        JPH::BodyInterface& bi = physics_.bodies();
        for (int side = 0; side < 2; ++side) {
            const JPH::BodyID body = side ? top->bodyB : top->bodyA;
            const Object* o = physics_.get(side ? top->b : top->a);
            if (!o || o->body != body || !o->desc.dynamic || !bi.IsAdded(body)) continue;
            bi.SetLinearAndAngularVelocity(body, toJolt((side ? top->velB : top->velA) * keep), toJolt((side ? top->spinB : top->spinA) * keep));
        }
    }
}

// Rubble lying on a floor weighs it down.
void Destruction::rubble() {
    std::map<uint32_t, std::pair<JPH::BodyID, std::set<ObjectId>>> fresh;
    for (const Physics::Rest& r : physics_.takeRests()) { auto& f = fresh[r.body.GetIndexAndSequenceNumber()]; f.first = r.body; f.second.insert(r.on); }
    JPH::BodyInterface& bi = physics_.bodies();
    std::erase_if(resting_, [&](auto& r) { return !bi.IsAdded(r.first) || bi.IsActive(r.first); });       // sleeping bodies stay listed
    for (auto& [key, f] : fresh)
        if (bi.IsAdded(f.first)) resting_.push_back({f.first, std::vector<ObjectId>(f.second.begin(), f.second.end())});
    if (tick_ % 15) return;
    std::map<int, float> load;
    for (auto& [body, on] : resting_) {
        const float w = 1.0f / std::max(1e-6f, [&] {
            JPH::BodyLockRead l(physics_.system().GetBodyLockInterface(), body);
            return l.Succeeded() && l.GetBody().IsDynamic() ? l.GetBody().GetMotionProperties()->GetInverseMass() : 1e6f;
        }()) * gravity_;
        for (ObjectId id : on) if (const int p = partOf(id); p >= 0 && isStanding(id)) load[p] += w / static_cast<float>(on.size());
    }
    for (size_t p = 0; p < parts_.size(); ++p) {
        if (parts_[p].object == kNoObject || !parts_[p].standing) continue;
        const auto l = load.find(static_cast<int>(p));
        const float now = l == load.end() ? 0 : l->second;
        if (std::abs(now - parts_[p].extra) > 0.02f * physics_.objects()[parts_[p].object].mass * gravity_ + 50) { parts_[p].extra = now; touch(static_cast<int>(p)); }
    }
}

// Torn steel joints: the beam still hangs from its bolts until they are pulled out.
void Destruction::hinges() {
    JPH::BodyInterface& bi = physics_.bodies();
    std::erase_if(hinges_, [&](Hinge& h) {
        const Object *a = physics_.get(h.a), *b = physics_.get(h.b);
        const bool dead = !a || !b || a->body == b->body || h.age > 60 * 20;
        const float dt = Physics::kStep;
        const bool torn = h.joint && h.joint->GetTotalLambdaPosition().Length() / dt > h.limit;
        const bool drifted = !dead && glm::distance(a->curr.pos + a->curr.rot * h.atA, b->curr.pos + b->curr.rot * h.atB) > 0.25f;
        if (!dead && !torn && !drifted) return false;
        if (h.joint) physics_.system().RemoveConstraint(h.joint);
        h.joint = nullptr;
        if (a) physics_.get(h.a)->pinned = false;
        if (b) physics_.get(h.b)->pinned = false;
        return true;
    });
    for (Hinge& h : hinges_) {
        Object *a = physics_.get(h.a), *b = physics_.get(h.b);
        if (h.joint) { ++h.age; continue; }
        if (!a->desc.dynamic && !b->desc.dynamic) continue;                // both still stand: nothing to hold yet
        const glm::vec3 at = a->curr.pos + a->curr.rot * h.atA;
        JPH::PointConstraintSettings s;
        s.mPoint1 = toJolt(at);
        s.mPoint2 = toJolt(b->curr.pos + b->curr.rot * h.atB);
        const JPH::BodyID ids[2] = {a->body, b->body};
        {
            JPH::BodyLockMultiWrite lock(physics_.system().GetBodyLockInterface(), ids, 2);
            if (!lock.GetBody(0) || !lock.GetBody(1)) continue;
            h.joint = static_cast<JPH::PointConstraint*>(s.Create(*lock.GetBody(0), *lock.GetBody(1)));
        }
        physics_.system().AddConstraint(h.joint);
        a->pinned = b->pinned = true;
        if (a->desc.dynamic) bi.ActivateBody(a->body);
        if (b->desc.dynamic) bi.ActivateBody(b->body);
    }
}

// Keeps the number of loose pieces within what the physics can carry. Small old pieces go first.
void Destruction::tidy() {
    std::erase_if(debris_, [&](ObjectId id) { const Object* o = physics_.get(id); return !o || !o->debris; });
    int spare = static_cast<int>(debris_.size()) - maxDebris;
    for (float limit : {0.004f, 0.012f, 0.03f, 1e9f})
        for (size_t i = 0; i < debris_.size() && spare > 0;) {
            const ObjectId id = debris_[i];
            if (partOf(id) >= 0 || solidVolume(*physics_.get(id)) > limit) { ++i; continue; }
            remove(id);                                                    // also takes it off this list
            --spare;
        }
}

void Destruction::blasts() {
    for (size_t i = 0; i < fuses_.size();) {
        if (--fuses_[i].first > 0) { ++i; continue; }
        const ObjectId id = fuses_[i].second;
        fuses_.erase(fuses_.begin() + static_cast<long>(i));
        const Object* o = physics_.get(id);
        if (!o || o->desc.blast <= 0) continue;
        const glm::vec3 at = o->curr.pos;
        const float kg = o->desc.blast;
        remove(id);
        if (kg >= kNuclear) nuclear_.push_back(at);
        else explode(at, kg, true);
    }
}

// A block of storeys cut off from its foundation can land on its own legs. Nothing ties those legs to the ground any more, so
// in reality they fold sideways. Here the feet on the side it leans to give way, which tips it over.
void Destruction::topple() {
    std::map<uint32_t, int> now;
    std::vector<ObjectId> first;                                           // one part of every big piece
    for (const Part& p : parts_) {
        const Object* o = p.object == kNoObject || p.standing ? nullptr : physics_.get(p.object);
        if (o && o->shared && o->desc.dynamic && now.emplace(o->body.GetIndexAndSequenceNumber(), 0).second) first.push_back(p.object);
    }
    JPH::BodyInterface& bi = physics_.bodies();
    std::vector<ObjectId> weak;
    struct Tip { ObjectId top; glm::vec3 spin, pivot; };
    std::vector<Tip> tips;
    for (ObjectId id : first) {
        const Object& o = *physics_.get(id);
        const std::vector<ObjectId> all = physics_.bodyMembers(id);
        if (all.size() < 25 || bi.GetLinearVelocity(o.body).Length() > (all.size() > 60 ? 1.5f : 0.5f) || bi.GetAngularVelocity(o.body).Length() > 0.15f) continue;
        if (std::any_of(all.begin(), all.end(), [&](ObjectId m) { return physics_.objects()[m].desc.armour > 0; })) continue;     // a plane stands on its wheels
        float lo = 1e9f, hi = -1e9f;
        glm::vec2 a(1e9f), b(-1e9f);
        ObjectId top = id;
        for (ObjectId m : all) {
            const Object& q = physics_.objects()[m];
            const float h = worldHalf(q).y;
            const glm::vec2 at(q.curr.pos.x, q.curr.pos.z);
            lo = std::min(lo, q.curr.pos.y - h);
            if (q.curr.pos.y + h > hi) { hi = q.curr.pos.y + h; top = m; }
            a = glm::min(a, at);
            b = glm::max(b, at);
        }
        if (hi - lo < 4) continue;
        const uint32_t key = o.body.GetIndexAndSequenceNumber();
        const auto seen = upright_.find(key);
        if ((now[key] = (seen == upright_.end() ? 0 : seen->second) + 1) < (all.size() > 60 ? 2 : 3)) continue;
        now[key] = 0;
        std::vector<ObjectId> feet;
        glm::vec3 mid(0);
        for (ObjectId m : all) { const Object& q = physics_.objects()[m]; if (q.curr.pos.y - worldHalf(q).y < lo + 0.6f && q.mass > 60) { feet.push_back(m); mid += q.curr.pos; } }
        if (feet.empty()) continue;
        glm::vec3 lean = toGlm(bi.GetCenterOfMassPosition(o.body)) - mid / static_cast<float>(feet.size());
        lean.y = 0;
        if (glm::length(lean) < 0.3f) lean += glm::vec3(random() - 0.5f, 0, random() - 0.5f);
        // A tower that lands on its feet would sink through one storey after the other. It leans over instead, the way it is narrow.
        const float high = hi - lo, narrow = std::max(3.0f, std::min(b.x - a.x, b.y - a.y));
        if (high > 1.3f * narrow) {
            (b.x - a.x < b.y - a.y ? lean.z : lean.x) *= 0.4f;
            const glm::vec3 way = glm::normalize(lean);
            tips.push_back({top, glm::cross(glm::vec3(0, 1, 0), way) * 0.65f * std::sqrt(gravity_ / high), glm::vec3(0, lo, 0) + mid * glm::vec3(1, 0, 1) / static_cast<float>(feet.size()) + way * narrow * 0.5f});
        }
        std::sort(feet.begin(), feet.end(), [&](ObjectId a, ObjectId b) { return glm::dot(physics_.objects()[a].curr.pos, lean) > glm::dot(physics_.objects()[b].curr.pos, lean); });
        feet.resize(std::clamp<size_t>(feet.size() * 2 / 3, 1, 10));
        weak.insert(weak.end(), feet.begin(), feet.end());
    }
    // The same goes for single columns and walls that lost every joint but still carry a stack of others.
    std::vector<std::pair<float, ObjectId>> posts;
    for (ObjectId id = 0; id < physics_.objects().size(); ++id) {
        const Object* o = physics_.get(id);
        if (!o || !o->desc.structural || !o->desc.dynamic || o->shared || o->desc.shape != ShapeKind::Box || o->desc.size.y < 1.4f || o->desc.size.y < 3 * std::min(o->desc.size.x, o->desc.size.z)) continue;
        if (o->desc.fill < 0.5f && o->desc.size.y < 2) continue;           // a shelf carries nothing
        if ((o->curr.rot * glm::vec3(0, 1, 0)).y < 0.97f || bi.GetLinearVelocity(o->body).Length() > 0.3f) continue;
        const uint32_t key = o->body.GetIndexAndSequenceNumber();
        const auto seen = upright_.find(key);
        if ((now[key] = (seen == upright_.end() ? 0 : seen->second) + 1) >= 3) posts.push_back({o->curr.pos.y, id});
    }
    std::sort(posts.begin(), posts.end());                                 // the lowest first: they carry the most
    for (size_t i = 0; i < posts.size() && i < 6; ++i) weak.push_back(posts[i].second);
    upright_ = std::move(now);
    for (ObjectId id : weak) {
        const Object* o = physics_.get(id);
        if (!o) continue;
        if (strength(o->desc.mat).breaks == Breaks::Bends) {
            bend(id, 40000, {0, -1, 0});
            for (std::vector<int> js = partOf(id) < 0 ? std::vector<int>{} : parts_[size_t(partOf(id))].joints; int j : js) breakJoint(j, false);
        } else shatter(id, o->curr.pos, 1.0f, {0, -1, 0}, 0.5f);
    }
    splitBodies();
    for (const Tip& t : tips) {
        const Object* o = physics_.get(t.top);
        if (!o || !o->desc.dynamic) continue;
        bi.SetLinearAndAngularVelocity(o->body, toJolt(glm::cross(t.spin, toGlm(bi.GetCenterOfMassPosition(o->body)) - t.pivot)), toJolt(t.spin));
    }
}

// ---------------------------------------------------------------- giving way

// The solver says how far every part gives under its load: a few millimetres. Drawn that small nobody would see that a building is in
// trouble. So what has changed since it was built is shown many times larger, and the parts really stand there. The loads are still
// worked out for the places at rest.
void Destruction::lean(Site& s) {
    if (s.small || s.frame.moves.size() != s.frameParts.size()) return;
    s.high = 0;
    float most = 0;
    for (size_t n = 0; n < s.frameParts.size(); ++n) {
        Part& k = parts_[size_t(s.frameParts[n])];
        const Move& m = s.frame.moves[n];
        s.high = std::max(s.high, place(k).pos.y);
        if (!k.known) { k.known = true; k.shift0 = glm::vec3(m.shift); k.turn0 = glm::vec3(m.turn); }
        if (!k.anchored) most = std::max(most, glm::distance(glm::vec3(m.shift), k.shift0));
    }
    // Tall ones may lean further.
    const float cap = std::min(0.75f, 0.10f + 0.013f * s.high), want = cap * (1 - std::exp(-most * kLarger / cap)), by = most > 2e-5f && want > 0.012f ? want / most : 0;
    bool any = false;
    for (size_t n = 0; n < s.frameParts.size(); ++n) {
        Part& k = parts_[size_t(s.frameParts[n])];
        const Object& o = physics_.objects()[k.object];
        if (k.anchored || o.shared || o.desc.dynamic) continue;
        const Move& m = s.frame.moves[n];
        k.shiftTo = (glm::vec3(m.shift) - k.shift0) * by;
        k.turnTo = (glm::vec3(m.turn) - k.turn0) * by;
        if (const float t = glm::length(k.turnTo); t > 0.12f) k.turnTo *= 0.12f / t;
        if (glm::length(k.shift) > 0.02f && glm::length(k.shiftTo) < glm::length(k.shift)) {      // what has given stays bent, also when the load finds another way
            k.shiftTo = glm::mix(k.shift, k.shiftTo, 0.25f);
            k.turnTo = glm::mix(k.turn, k.turnTo, 0.25f);
        }
        if (glm::distance(k.shiftTo, k.shift) < 0.008f && glm::distance(k.turnTo, k.turn) < 0.001f) continue;
        if (!k.leans) { k.leans = true; k.rest = o.curr; }
        any = true;
    }
    s.leaning = s.leaning || any;
}

void Destruction::leaning() {
    if (std::none_of(sites_.begin(), sites_.end(), [](const Site& s) { return s.leaning; })) return;
    for (Site& s : sites_) {
        if (!s.leaning) continue;
        const float quick = s.groan > 0 ? 0.07f : 0.045f;
        glm::vec3 lo(1e9f), hi(-1e9f);
        s.leaning = false;
        for (size_t n = 0; n < s.frameParts.size(); ++n) {
            Part& k = parts_[size_t(s.frameParts[n])];
            if (!k.leans || k.object == kNoObject || !k.standing) continue;
            const glm::vec3 a = k.shiftTo - k.shift, b = k.turnTo - k.turn;
            if (glm::dot(a, a) < 1e-6f && glm::dot(b, b) < 1e-7f) continue;
            s.leaning = true;
            if (s.frameParts.size() > 500 && (n + static_cast<size_t>(tick_)) % 2) continue;       // big ones take turns
            const float step = s.frameParts.size() > 500 ? 2 * quick : quick;
            k.shift += a * step;
            k.turn += b * step;
            const float t = glm::length(k.turn);
            const glm::quat q = t > 1e-6f ? glm::angleAxis(t, k.turn / t) : glm::quat(1, 0, 0, 0);
            physics_.pose(k.object, {k.rest.pos + k.shift, glm::normalize(q * k.rest.rot)});
            if (glm::dot(a, a) < 6e-4f) continue;            // too little to wake anything for
            lo = glm::min(lo, k.rest.pos);
            hi = glm::max(hi, k.rest.pos);
        }
        if (s.leaning && tick_ % 12 == 0 && hi.x >= lo.x) physics_.wake(lo - glm::vec3(1), hi + glm::vec3(1));      // what lies on its floors comes along
    }
}

// Before anything is mended the props push everything back to where it belongs.
void Destruction::straighten(int site) {
    for (Part& k : parts_) {
        if (k.site != site || !k.leans || k.object == kNoObject) continue;
        if (k.standing) physics_.pose(k.object, k.rest);
        k.leans = false;
        k.shift = k.turn = k.shiftTo = k.turnTo = glm::vec3(0);
    }
    sites_[size_t(site)].leaning = false;
}

// Nothing that is as big as a house is one stiff block. What tips over breaks across the middle, and a wide piece that drops breaks along it.
void Destruction::snap() {
    std::set<uint32_t> seen;
    std::vector<ObjectId> first;
    for (const Part& p : parts_) {
        const Object* o = p.object == kNoObject || p.standing ? nullptr : physics_.get(p.object);
        if (o && o->shared && o->desc.dynamic && seen.insert(o->body.GetIndexAndSequenceNumber()).second) first.push_back(p.object);
    }
    JPH::BodyInterface& bi = physics_.bodies();
    for (ObjectId id : first) {
        const Object& o = *physics_.get(id);
        if (!bi.IsActive(o.body)) continue;
        const float spin = bi.GetAngularVelocity(o.body).Length(), fall = -bi.GetLinearVelocity(o.body).GetY();
        if (spin < 0.10f && fall < 4) continue;
        const std::vector<ObjectId> all = physics_.bodyMembers(id);
        if (all.size() > 8 && fall > 1.2f)                   // it trails dust, most of it where it breaks
            for (size_t i = 0; i < 2 + std::min<size_t>(4, all.size() / 20); ++i) {
                const glm::vec3 at = physics_.objects()[all[rng_() % all.size()]].curr.pos;
                puff(at, {4 * (random() - 0.5f), -0.3f * fall, 4 * (random() - 0.5f)}, 2.6f + 1.8f * random(), 15, MaterialId::Concrete);
            }
        if (all.size() < 30 || std::any_of(all.begin(), all.end(), [&](ObjectId m) { return physics_.objects()[m].desc.armour > 0; })) continue;
        const int p0 = partOf(id);
        if (p0 < 0 || parts_[size_t(p0)].plan < 0) continue;
        // Its own upright, and how big it is that way and across.
        const glm::mat3 now = glm::mat3_cast(o.curr.rot * glm::inverse(plans_[size_t(parts_[size_t(p0)].plan)].desc.at.rot));
        glm::vec3 lo(1e9f), hi(-1e9f);
        for (ObjectId m : all) { const glm::vec3 at = glm::transpose(now) * physics_.objects()[m].curr.pos; lo = glm::min(lo, at); hi = glm::max(hi, at); }
        const glm::vec3 size = hi - lo;
        const float upright = now[1].y;                      // 1: straight up
        int axis = -1;
        if (upright < 0.985f && upright > 0.2f && spin > 0.10f && size.y > 13 && size.y > 0.9f * std::min(size.x, size.z)) axis = 1;
        else if (fall > 4 && std::max(size.x, size.z) > 11) axis = size.x > size.z ? 0 : 2;
        if (axis < 0) continue;
        const float at = lo[axis] + size[axis] * (axis == 1 ? 0.36f + 0.22f * random() : 0.35f + 0.3f * random());
        const glm::vec3 along = now[axis];
        std::set<int> cut;
        for (ObjectId m : all) {
            const int p = partOf(m);
            if (p < 0) continue;
            const bool above = glm::dot(physics_.objects()[m].curr.pos, along) > at;
            for (int j : parts_[size_t(p)].joints) {
                const Joint& k = joints_[size_t(j)];
                if (above != glm::dot(physics_.objects()[parts_[size_t(k.a == p ? k.b : k.a)].object].curr.pos, along) > at) cut.insert(j);
            }
        }
        int n = 0;
        for (int j : cut) breakJoint(j, n++ % 3 == 0);
        // The far part lags behind the turning, so a gap opens.
        std::vector<ObjectId> far;
        for (ObjectId m : all) if (physics_.get(m) && glm::dot(physics_.objects()[m].curr.pos, along) > at) far.push_back(m);
        splitBodies();
        if (far.empty() || !physics_.get(far[0])) continue;
        const JPH::BodyID body = physics_.objects()[far[0]].body;
        if (axis == 1) bi.SetAngularVelocity(body, bi.GetAngularVelocity(body) * 0.55f);
        else bi.SetAngularVelocity(body, bi.GetAngularVelocity(body) + toJolt(glm::cross(glm::vec3(0, 1, 0), along) * -0.25f));
    }
}

void Destruction::waves() {
    if (fronts_.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    int panes = 0;
    for (Front& w : fronts_) {
        w.r += kWave * Physics::kStep;
        const float size = w.size;
        if (w.r < 11 * size && w.r > 2 * size)               // dust jumps up from the ground as it passes
            for (int i = 0; i < 7; ++i) {
                const float a = 6.2831853f * random();
                puff({w.at.x + std::cos(a) * w.r, w.at.y + 0.2f, w.at.z + std::sin(a) * w.r}, {std::cos(a) * 5, 0.6f, std::sin(a) * 5}, 0.35f + 0.10f * size, 2, MaterialId::Concrete);
            }
        while (w.next < w.met.size() && w.met[w.next].first < w.r && panes < 40) {
            const auto [d, id] = w.met[w.next++];
            const Object* o = physics_.get(id);
            if (!o) continue;
            const glm::vec3 way = safeDir(o->curr.pos - w.at);
            const float force = size / std::max(d, 1.0f);    // 1 at the edge of the fireball
            if (o->desc.mat == MaterialId::Glass && (o->desc.structural || o->desc.dynamic)) {
                if (random() > 34 * force - 1.0f) continue;  // the further, the more of them hold
                ++panes;
                if (panes < 9) take(id, 60000, o->curr.pos, way, std::min(9.0f, 40 * force));
                else { puff(o->curr.pos, way * 2.0f, 0.4f, 5, MaterialId::Glass); if (panes % 4 == 0) noise(Noise::Break, o->curr.pos, MaterialId::Glass, solidVolume(*o)); remove(id); }
            } else if (o->desc.dynamic && !o->shared) {
                const glm::vec3 e = extentOf(*o);
                const float v = std::min(5.0f, 260.0f * force * std::max({e.x * e.y, e.y * e.z, e.x * e.z}) / std::max(o->mass, 0.5f));
                if (v > 0.3f) bi.AddLinearVelocity(o->body, toJolt((way + glm::vec3(0, 0.35f, 0)) * v));
            }
        }
    }
    std::erase_if(fronts_, [](const Front& w) { return w.next >= w.met.size() && w.r > 11 * w.size; });
    if (!panes) return;
    release();
    splitBodies();
}

// Everything beside this piece of the path is met exactly once, because the next piece begins where this one ends.
void Destruction::boom(glm::vec3 from, glm::vec3 to, float mach, ObjectId self) {
    const float length = glm::distance(from, to);
    if (length < 0.01f || mach <= 1) return;
    const glm::vec3 dir = (to - from) / length;
    const Object* own = physics_.get(self);
    const auto& spots = physics_.spots();
    const float lag = std::sqrt(mach * mach - 1) / (mach * kWave * Physics::kStep), strong = std::min(1.6f, 0.9f + mach * 0.35f);
    for (ObjectId i = 0; i < physics_.objects().size(); ++i) {
        const glm::vec3 off = spots[i].pos - from;
        const float along = glm::dot(off, dir);
        if (along < 0 || along >= length || spots[i].reach > 9) continue;
        const glm::vec3 side = off - dir * along;
        const float d = glm::length(side);
        if (d > kBoomReach) continue;
        const Object& o = physics_.objects()[i];
        if (!o.alive || o.desc.armour > 0 || (own && o.body == own->body)) continue;
        const bool pane = o.desc.mat == MaterialId::Glass && (o.desc.structural || o.desc.dynamic);
        if (pane ? random() > strong * (1.25f - 1.25f * d / kBoomReach) : !o.desc.dynamic || o.shared || d > 45 || o.mass > 250) continue;
        shocks_.push_back({tick_ + 1 + static_cast<int>(d * lag + random() * 3), i, 1 - d / kBoomReach, d > 0.5f ? glm::normalize(side / d + dir * 0.6f) : dir});
    }
    // Dust and spray jump up under it.
    if (from.y < 45 && puffs_.size() < 300) for (float s : {-1.0f, 1.0f}) {
        const glm::vec3 out = glm::cross(dir, glm::vec3(0, s, 0)) * (4 + 6 * random());
        puff({from.x + out.x, 0.3f, from.z + out.z}, out * 0.5f + dir * 6.0f + glm::vec3(0, 2, 0), 1.6f * (1.2f - from.y / 45), 8, MaterialId::Concrete);
    }
}

void Destruction::shocks() {
    if (shocks_.empty()) return;
    JPH::BodyInterface& bi = physics_.bodies();
    int panes = 0;
    std::erase_if(shocks_, [&](const Shock& s) {
        if (s.due > tick_ || panes >= 40) return false;
        const Object* o = physics_.get(s.id);
        if (!o) return true;
        if (o->desc.mat == MaterialId::Glass) {
            ++panes;
            ++boomed_;
            if (panes < 7) take(s.id, 60000, o->curr.pos, s.way, 3 + 5 * s.push);
            else { puff(o->curr.pos, s.way * 3.0f, 0.4f, 5, MaterialId::Glass); if (panes % 4 == 0) noise(Noise::Break, o->curr.pos, MaterialId::Glass, solidVolume(*o)); remove(s.id); }
        } else if (o->desc.dynamic && !o->shared) {
            const glm::vec3 e = extentOf(*o);
            const float v = std::min(5.0f, 60.0f * s.push * std::max({e.x * e.y, e.y * e.z, e.x * e.z}) / std::max(o->mass, 0.5f));
            if (v > 0.3f) bi.AddLinearVelocity(o->body, toJolt((s.way + glm::vec3(0, 0.35f, 0)) * v));
        }
        return true;
    });
    if (!panes) return;
    release();
    splitBodies();
}

void Destruction::step() {
    ++tick_;
    impacts();
    blasts();
    release();
    splitBodies();
    rubble();
    loads();
    release();
    splitBodies();
    hinges();
    waves();
    shocks();
    leaning();
    if (tick_ % 10 == 0) tidy();
    if (tick_ % 12 == 0) snap();
    if (tick_ % 20 == 0) topple();
    std::erase_if(squashed_, [&](ObjectId i) {                             // rubber springs back
        Object* o = physics_.get(i);
        if (!o || o->desc.mat != MaterialId::Rubber) return true;
        o->squashSpeed += (-900.0f * o->squash - 14.0f * o->squashSpeed) * Physics::kStep;
        o->squash = std::clamp(o->squash + o->squashSpeed * Physics::kStep, -0.12f, 0.35f);
        if (std::abs(o->squash) >= 1e-3f || std::abs(o->squashSpeed) >= 0.02f) return false;
        o->squash = o->squashSpeed = 0;
        return true;
    });
}
} // namespace fr
