#include "tools/arsenal.h"
#include <algorithm>
#include <cmath>

namespace fr {
void Arsenal::clear() {
    dropCables();
    boosters_.clear();
    rockets_.clear();
    timers_.clear();
    traces_.clear();
    shots_.clear();
    strikes_.clear();
    beam_.reset(); spray_.reset(); chip_.reset();
    wait_ = kick_ = 0;
}

glm::vec3 Arsenal::spot(const End& e, float alpha) const {
    if (e.on == kNoObject || !physics_.get(e.on)) return e.at;
    const Object& o = physics_.objects()[e.on];
    return glm::mix(o.prev.pos, o.curr.pos, alpha) + glm::slerp(o.prev.rot, o.curr.rot, alpha) * e.at;
}
std::optional<Arsenal::End> Arsenal::attach(const Aim& aim, float reach) const {
    const auto hit = pick(physics_, aim, reach);
    if (!hit) return std::nullopt;
    const Object& o = physics_.objects()[hit->object];
    if (!o.desc.dynamic && !o.desc.structural) return End{kNoObject, hit->point};              // the ground, a wall of the yard
    return End{hit->object, glm::inverse(o.curr.rot) * (hit->point - o.curr.pos)};
}
glm::vec3 Arsenal::scatter(glm::vec3 dir, float wide) {
    const glm::vec3 r(random() - 0.5f, random() - 0.5f, random() - 0.5f);
    return glm::normalize(dir + r * wide);
}

// A round goes through what it breaks and loses a third of its energy each time.
void Arsenal::bullet(const Aim& aim, glm::vec3 dir, float energy, float reach, int through, bool heavy) {
    const float skip = std::max(0.0f, glm::dot(aim.eye - aim.origin, aim.dir));             // third person: start at the player, not at the camera
    const auto hits = physics_.raycastAll(aim.origin + aim.dir * skip, dir, reach);
    glm::vec3 end = aim.origin + aim.dir * skip + dir * reach;
    int n = 0;
    for (const RayHit& h : hits) {
        const Object* o = physics_.get(h.object);
        if (!o) continue;                                    // the round before it already took it away
        end = h.point;
        const bool solid = !o->desc.dynamic && !o->desc.structural;
        destruction_.hit(h.object, h.point, dir, energy * power, 2.5f);
        if (solid || ++n >= through) break;
        energy *= 0.67f;
        end = h.point + dir * 2.0f;
    }
    traces_.push_back({muzzle_, end, 0, heavy});
}

std::string Arsenal::press(Tool t, const Aim& aim) {
    if (wait_ > 0) return {};
    switch (t) {
    case Tool::Scatter:
        for (int i = 0; i < 9; ++i) bullet(aim, scatter(aim.dir, 0.13f), 1500, 45, 1, false);
        wait_ = 0.55f; kick_ = 1; shots_.push_back(t);
        break;
    case Tool::Rifle: bullet(aim, aim.dir, 16000, 200, 5, true); wait_ = 0.7f; kick_ = 1; shots_.push_back(t); break;
    case Tool::Cannon: {
        ObjectDesc d;
        d.name = "Cannon ball";
        d.shape = ShapeKind::Sphere;
        d.size = glm::vec3(0.37f);
        d.mat = MaterialId::Steel;
        d.fill = 0.96f;
        d.tint = glm::vec3(0.16f);
        d.fast = true;
        d.at.pos = aim.eye + aim.dir * 1.1f;
        if (const auto h = physics_.raycast(aim.eye, aim.dir, 1.4f)) d.at.pos = aim.eye + aim.dir * std::max(0.3f, h->distance - 0.25f);
        const ObjectId id = physics_.add(d, true);
        if (id == kNoObject) return "No room for more objects";
        physics_.bodies().SetLinearVelocity(physics_.get(id)->body, toJolt(aim.dir * 42.0f * std::sqrt(power)));
        wait_ = 0.7f; kick_ = 1; shots_.push_back(t);
        break;
    }
    case Tool::Grenade: case Tool::Pipe: {
        const bool pipe = t == Tool::Pipe;
        if (timers_.size() >= kMaxThrown) return "Wait for the others to go off";
        ObjectDesc d;
        d.name = pipe ? "Pipe bomb" : "Grenade";
        d.shape = ShapeKind::Cylinder;
        d.size = pipe ? glm::vec3(0.09f, 0.34f, 0.09f) : glm::vec3(0.11f, 0.24f, 0.11f);
        d.mat = MaterialId::Steel;
        d.fill = 0.4f;
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        d.tint = pipe ? glm::vec3(0.20f, 0.21f, 0.23f) : glm::vec3(0.50f, 0.06f, 0.03f);
        d.fast = true;
        d.at.pos = aim.eye + aim.dir * 0.8f;
        if (const auto h = physics_.raycast(aim.eye, aim.dir, 1.1f)) d.at.pos = aim.eye + aim.dir * std::max(0.2f, h->distance - 0.3f);
        const ObjectId id = physics_.add(d, true);
        if (id == kNoObject) return "No room for more objects";
        physics_.bodies().SetLinearVelocity(physics_.get(id)->body, toJolt(aim.dir * (pipe ? 21.0f : 17.0f) + glm::vec3(0, 2.5f, 0)));
        physics_.bodies().SetAngularVelocity(physics_.get(id)->body, toJolt(glm::vec3(6, 1, 4)));
        if (pipe) timers_.push_back({id, 20, 5, true, aim.dir * 21.0f + glm::vec3(0, 2.5f, 0)});
        else timers_.push_back({id, 2.5f, 2.5f});
        wait_ = 0.35f; shots_.push_back(t);
        break;
    }
    case Tool::Rocket: rockets_.push_back({aim.eye + aim.dir * 0.8f, aim.dir * 45.0f}); wait_ = 0.6f; kick_ = 1; shots_.push_back(t); break;
    case Tool::Bomb: case Tool::Nitro: {
        const bool bomb = t == Tool::Bomb;
        const auto h = pick(physics_, aim, kPlace);
        if (!h) return "Point at a spot within reach";
        if (bomb && timers_.size() >= kMaxThrown) return "Wait for the others to go off";
        ObjectDesc d;
        d.name = bomb ? "Bomb" : "Nitro can";
        d.shape = bomb ? ShapeKind::Box : ShapeKind::Barrel;
        d.size = bomb ? glm::vec3(0.52f, 0.30f, 0.34f) : glm::vec3(0.42f, 0.62f, 0.42f);
        d.mat = MaterialId::Steel;
        d.fill = 0.15f;
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        d.tint = bomb ? glm::vec3(0.10f, 0.11f, 0.12f) : glm::vec3(0.85f, 0.62f, 0.03f);
        if (!bomb) d.blast = 6 * power;
        d.at.pos = h->point - aim.dir * 0.30f;
        d.at.pos.y = std::max(d.at.pos.y, h->point.y) + (aim.dir.y < -0.15f ? d.size.y * 0.5f : 0.0f);
        d.at.rot = glm::angleAxis(std::atan2(-aim.dir.x, -aim.dir.z), glm::vec3(0, 1, 0));
        const ObjectId id = physics_.add(d, true);
        if (id == kNoObject) return "No room for more objects";
        wait_ = 0.25f; shots_.push_back(t);
        if (bomb) { timers_.push_back({id, 5, 10}); return "Five seconds. Run!"; }
        break;
    }
    case Tool::Strike: {
        const auto h = pick(physics_, aim, 200);
        if (!h) return "Point at a spot on the ground or on a building";
        if (!strikes_.empty()) return "The planes are on their way";
        mark_ = h->point;
        const glm::vec3 across = glm::normalize(glm::vec3(-aim.dir.z, 0, aim.dir.x) + glm::vec3(1e-4f, 0, 0));
        for (int i = 0; i < 8; ++i) strikes_.push_back({2.0f + 0.16f * static_cast<float>(i), mark_ + across * (static_cast<float>(i) - 3.5f) * 3.2f + glm::vec3(random() - 0.5f, 0, random() - 0.5f) * 2.0f + glm::vec3(0, 75, 0)});
        wait_ = 0.5f; shots_.push_back(t);
        return "Bombs on the way";
    }
    case Tool::Winch: {
        const auto e = attach(aim, 45);
        if (!e) return "Point at something within 45 m";
        if (!first_) { if (cables_.size() >= kMaxCables) return "Six cables is all there is. X takes them away"; first_ = e; shots_.push_back(t); return "Now click the other end"; }
        if (first_->on == kNoObject && e->on == kNoObject) { first_.reset(); return "One end must be on something that can move or break"; }
        if (first_->on == e->on) { first_.reset(); return "Both ends are on the same thing"; }
        cables_.push_back({*first_, *e, glm::distance(spot(*first_), spot(*e)) * 1.02f});
        first_.reset();
        shots_.push_back(t);
        return "Cable fixed.  R  reels it in";
    }
    case Tool::Booster: {
        if (boosters_.size() >= kMaxBoosters) return "All ten boosters are out. R ignites them, X takes them away";
        const auto e = attach(aim, kPlace);
        if (!e || e->on == kNoObject) return "Point at something that can move or break";
        boosters_.push_back({*e, glm::inverse(physics_.get(e->on)->curr.rot) * aim.dir});
        wait_ = 0.15f; shots_.push_back(t);
        return std::to_string(boosters_.size()) + (boosters_.size() == 1 ? " booster.  R  ignites it" : " boosters.  R  ignites them");
    }
    default: break;
    }
    return {};
}

int Arsenal::ignite() {
    int n = 0;
    for (Booster& b : boosters_) if (b.left < 0) { b.left = 7; ++n; }
    return n;
}
bool Arsenal::reel() { reeling_ = !reeling_ && !cables_.empty(); return reeling_; }

// Pulls on a loose object, or on a part that still stands until its joints give.
void Arsenal::pullAt(const End& e, glm::vec3 force, float& strain) {
    const Object* o = physics_.get(e.on);
    if (!o) return;
    if (o->desc.dynamic) {
        strain = 0;
        physics_.bodies().ActivateBody(o->body);
        physics_.bodies().AddForce(o->body, toJolt(force), toJolt(spot(e)));
        return;
    }
    const float size = glm::length(force);
    if (size < 1) return;
    strain += Physics::kStep;                                // whatever holds it tires, so that a long pull always wins
    destruction_.pull(e.on, force, size * (1 + strain * 0.8f));
}

void Arsenal::burnBoosters() {
    std::erase_if(boosters_, [&](const Booster& b) { return !physics_.get(b.on.on) || (b.left >= 0 && b.left < Physics::kStep); });
    for (Booster& b : boosters_) {
        if (b.left < 0) continue;
        b.left -= Physics::kStep;
        const Object& o = *physics_.get(b.on.on);
        const glm::vec3 dir = o.curr.rot * b.dir;
        // Enough for a car to fly. Light things get less, or they would leave the map at once.
        const float mass = physics_.bodyMass(b.on.on), push = o.desc.dynamic ? std::min(26000.0f, mass * 38.0f) : 90000.0f;
        const glm::vec3 v = toGlm(physics_.bodies().GetPointVelocity(o.body, toJolt(spot(b.on))));
        if (!o.desc.dynamic || glm::dot(v, dir) < 32) pullAt(b.on, dir * push * power, b.strain);
        if (static_cast<int>(b.left * 60) % 12 == 0) fire_.heat(b.on.on, 0.05f);
    }
}

void Arsenal::pullCables() {
    std::erase_if(cables_, [&](const Cable& c) { return (c.a.on != kNoObject && !physics_.get(c.a.on)) || (c.b.on != kNoObject && !physics_.get(c.b.on)); });
    if (first_ && first_->on != kNoObject && !physics_.get(first_->on)) first_.reset();
    if (cables_.empty()) reeling_ = false;
    JPH::BodyInterface& bi = physics_.bodies();
    for (Cable& c : cables_) {
        const glm::vec3 a = spot(c.a), b = spot(c.b), v = b - a;
        const float d = glm::length(v);
        if (d < 0.05f) continue;
        const Object *A = c.a.on == kNoObject ? nullptr : physics_.get(c.a.on), *B = c.b.on == kNoObject ? nullptr : physics_.get(c.b.on);
        const bool freeA = A && A->desc.dynamic, freeB = B && B->desc.dynamic;
        if (reeling_ && c.length > 1.0f) c.length = std::max(1.0f, std::min(c.length, d + 0.6f) - 3.5f * Physics::kStep);
        const float over = d - c.length;
        if (over <= 0) { c.strain = 0; continue; }
        const glm::vec3 n = v / d;
        // The force that would close the gap smoothly, up to what the cable and the winch can bear.
        const float ma = freeA ? physics_.bodyMass(c.a.on) : 1e9f, mb = freeB ? physics_.bodyMass(c.b.on) : 1e9f, m = 1 / (1 / ma + 1 / mb);
        const glm::vec3 va = freeA ? toGlm(bi.GetPointVelocity(A->body, toJolt(a))) : glm::vec3(0), vb = freeB ? toGlm(bi.GetPointVelocity(B->body, toJolt(b))) : glm::vec3(0);
        const float parting = glm::dot(vb - va, n), want = std::min(7.0f, over * 5);
        const float force = freeA || freeB ? std::clamp(m * (parting + want) / Physics::kStep * 0.25f, 0.0f, 400000.0f) : std::min(3.0e6f, over * 700000.0f);
        float s = c.strain;
        pullAt(c.a, n * force * power, s);
        float t = c.strain;
        pullAt(c.b, -n * force * power, t);
        c.strain = std::max(s, t);
    }
}

void Arsenal::step(Tool t, const Aim& aim, bool held) {
    const float dt = Physics::kStep;
    wait_ = std::max(0.0f, wait_ - dt);
    kick_ = std::max(0.0f, kick_ - dt * 5);
    ++beat_;
    for (Trace& r : traces_) r.age += dt;
    std::erase_if(traces_, [](const Trace& r) { return r.age > 0.09f; });
    beam_.reset(); spray_.reset(); chip_.reset();
    if (held && t == Tool::Rotary && beat_ % 4 == 0) { bullet(aim, scatter(aim.dir, 0.028f), 2300, 120, 1, false); kick_ = 0.6f; shots_.push_back(t); }
    if (held && t == Tool::Drill) if (const auto h = pick(physics_, aim, 3.6f)) {
        chip_ = h->point;
        if (beat_ % 6 == 0) { destruction_.hit(h->object, h->point, aim.dir, 1900 * power, 1.2f); kick_ = 0.4f; }
    }
    if (held && t == Tool::Laser) {
        const auto h = pick(physics_, aim, kLaserReach);
        beam_ = h ? h->point : aim.eye + aim.dir * kLaserReach;
        if (h && beat_ % 10 == 0) {
            fire_.heat(h->object, 0.6f);
            destruction_.cut(h->object, h->point);
        }
    }
    if (held && (t == Tool::Flame || t == Tool::Extinguisher)) {
        spray_ = aim.dir;
        if (beat_ % 3 == 0) if (const auto h = pick(physics_, {aim.origin, scatter(aim.dir, 0.22f), aim.eye}, kFlameReach)) {
            if (t == Tool::Flame) fire_.heat(h->object, 0.22f);
            else for (ObjectId i = 0; i < physics_.objects().size(); ++i) if (physics_.objects()[i].alive && glm::distance(physics_.objects()[i].curr.pos, h->point) < 3.2f) fire_.heat(i, -0.5f);
        }
    }
    // Bombs from above fall like the rockets fly.
    for (auto& [left, at] : strikes_) left -= dt;
    for (const auto& [left, at] : strikes_) if (left <= 0) rockets_.push_back({at, {0, -55, 0}, 0, 4, true});
    std::erase_if(strikes_, [](const auto& s) { return s.first <= 0; });
    std::vector<std::pair<glm::vec3, float>> bangs;
    for (Rocket& r : rockets_) {
        r.age += dt;
        const glm::vec3 go = r.vel * dt;
        const float len = glm::length(go);
        if (const auto h = physics_.raycast(r.pos, go / len, len + 0.1f)) { bangs.push_back({h->point - go / len * 0.12f, r.kg}); r.age = 1e9f; }
        r.pos += go;
        if (!r.bomb && r.age < 1e8f) r.vel.y -= 1.2f * dt;
    }
    std::erase_if(rockets_, [](const Rocket& r) { return r.age > 6; });
    for (Timer& k : timers_) {
        const Object* o = physics_.get(k.id);
        if (!o) { k.left = 1e9f; continue; }
        if (k.touch) {
            // It hits something in the coming step, or it was knocked about in the last one.
            const glm::vec3 v = toGlm(physics_.bodies().GetLinearVelocity(o->body));
            const float fast = glm::length(v), far = fast * dt + 0.20f;
            const auto hit = fast > 0.5f ? physics_.probe(o->curr.pos, v / fast, far, k.id) : std::nullopt;
            if (hit || fast < 0.5f || glm::distance(v, k.vel) > 1.2f) { bangs.push_back({hit ? hit->point - v / fast * 0.1f : o->curr.pos, k.kg}); physics_.remove(k.id); k.left = 1e9f; continue; }
            k.vel = v;
        }
        if ((k.left -= dt) <= 0) { bangs.push_back({o->curr.pos, k.kg}); physics_.remove(k.id); k.left = 1e9f; }
    }
    std::erase_if(timers_, [](const Timer& k) { return k.left > 1e8f; });
    for (auto& [at, kg] : bangs) destruction_.explode(at, kg * power);
    burnBoosters();
    pullCables();
}
} // namespace fr
