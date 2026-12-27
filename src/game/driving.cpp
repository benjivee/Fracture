// Getting in and out of vehicles, driving them, and how their wheels, tracks and launchers look.
#include "game/keys.h"
#include "game/app.h"
#include "game/look.h"
#include "render/cells.h"
#include "game/military.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <glm/gtx/quaternion.hpp>

namespace fr {
namespace {
const glm::vec3 kForward(1, 0, 0), kMouth(-1.0f, 2.62f, 0);  // the rocket launcher sits on the turret
float headingOf(glm::vec3 f) { return std::atan2(-f.x, -f.z); }   // the player's yaw that looks along f
glm::quat facing(glm::vec3 dir) { return glm::rotation(kForward, glm::normalize(dir)); }
} // namespace

ObjectId App::ownVehicle(const Grabber::Aim& now) const {
    if (const auto hit = pick(*physics_, now, 7))      // a boat lies lower than the quay, so it can be reached from further
        if (const ObjectId f = garage_->frameOf(hit->object); f != kNoObject && glm::distance(hit->point, now.eye) < (std::string_view(physics_->objects()[f].desc.name) == "Boat" ? 7.0f : Grabber::kReach)) return f;
    return kNoObject;
}

bool App::board(ObjectId part) {
    if (work_.active()) { say("No driving in a challenge"); return false; }
    const ObjectId frame = garage_->frameOf(part);
    if (frame == kNoObject || !garage_->enter(frame)) return false;
    onFootView_ = player_->view();
    if (player_->view() == Player::View::First) player_->setView(Player::View::Behind);
    seat();
    seat();                                                  // twice, so that nothing is left of where the player stood
    const float yaw = headingOf(garage_->rotation(*garage_->driven(), 1) * kForward);
    player_->look(std::remainder(yaw - player_->yaw(), 6.2831853f), -0.20f - player_->pitch());
    lookedAt_ = -10;
    lowest_.clear();                                         // its parts are no longer counted with the parked cars
    say(std::string(garage_->driven()->model->name) + ".  {E}  gets out");
    return true;
}

void App::getOut() {
    const float yaw = player_->yaw();
    const glm::vec3 at = garage_->leave();
    player_->dismount();
    player_->teleport(at, yaw, 0);
    player_->setView(onFootView_);
}

void App::bring(VehicleKind k) {
    if (garage_->driven()) getOut();
    const auto got = garage_->fetch(k, player_->feet(1), player_->yaw());
    if (!got) { say(k == VehicleKind::Boat ? "No free water for it. Try again at the harbour" : "No room for it here. Try an open spot"); return; }
    using Where = Garage::Where;
    if (got->where != Where::Here) {                         // the player goes to it
        grabber_->release();
        player_->teleport(got->at + glm::vec3(0, 1, -9), -1.5707963f, 0);
        fromHome_ = false;
    }
    whole_.resize(destruction_->sites().size());
    recount_ = 0;
    parkedCars_ = 0;                                         // an old one may have made room: not a wreck
    boardSoon_ = got->frame;                                 // it needs one step of physics first
    broughtTo_ = got->where;
}

// Four to begin with, at the city gate where the game starts.
void App::parkVehicles() {
    if (own_) return;                                        // challenges are done on foot
    garage_->spawn(VehicleKind::Racer, {114.5f, 0.02f, 29.6f}, 0);
    garage_->spawn(VehicleKind::Bulldozer, {107.5f, 0.02f, 35.0f}, 0);
    garage_->spawn(VehicleKind::RamTruck, {107.0f, 0.02f, 29.0f}, 0);
    garage_->spawn(VehicleKind::RocketTruck, {114.8f, 0.02f, 35.0f}, 0);
    parkMilitary(*garage_);
    parkPlanes(*garage_);
    whole_.resize(destruction_->sites().size());             // each one is a small site of its own
    recount_ = 0;
}

void App::dropNuke() {
    const Garage::Vehicle& v = *garage_->driven();
    if (garage_->height(v) < 6) { say("Take off first. The bomb needs room to fall"); return; }
    if (disasters_->dropNuke(garage_->place(v, v.model->mouth - glm::vec3(0, 0.9f, 0), 1), garage_->velocity(v))) say("Nuclear bomb away");
    else if (clock_ > nextShot_) { say("The next bomb is not ready yet"); nextShot_ = clock_ + 1; }
}

void App::driveInput(const Input& in, float dt) {
    const Garage::Vehicle& v = *garage_->driven();
    if (in.grab) { getOut(); return; }
    const VehicleModel& m = *v.model;
    using Fly = VehicleModel::Fly;
    const bool swing = m.crane && (in.throwIt || garage_->input.swing);
    garage_->input = menu_ ? DriveInput{} : DriveInput{in.move.move.y, in.move.move.x, in.move.jump, in.move.sprint, player_->gaze(1).forward, swing};
    if (m.fly != Fly::No) {
        if (v.away && messageTime_ <= 0) say("Nothing but open country out here. Turning back");
        if (m.fly == Fly::Wings && v.cruise > 0) {
            // A and D turn the view, and the plane follows it. Its nose keeps the height the driver looks at.
            player_->look(-in.move.move.x * m.turn * 1.15f * dt, 0);
        }
        if (in.turn && m.nukes) dropNuke();
        if (in.throwIt && m.nukes && !m.rockets) dropNuke();
    } else if (in.turn && m.crane) {
        const float c = garage_->reel();
        say(c < 7 ? "Short cable: the ball swings high" : c < 9 ? "Middle cable" : "Long cable: the ball hangs low");
    } else if (in.turn) {
        if ((garage_->rotation(v, 1) * glm::vec3(0, 1, 0)).y < 0.7f) { garage_->upright(); say("Back on its wheels"); }
        else say("{R}  puts it back on its wheels after a roll");
    }
    if (v.over == 60) say("Press  {R}  to put it back on its wheels");
    // The camera swings round behind the vehicle, unless the player is looking about.
    if (in.look != glm::vec2(0)) lookedAt_ = clock_;
    const float fast = garage_->speed(v);
    if (clock_ - lookedAt_ > 0.9f && std::abs(fast) > 1.5f && !m.cannon && !m.crane && (m.fly != Fly::Wings || v.cruise <= 0)) {
        const float ease = 1 - std::exp(-2.6f * dt);
        const float off = std::remainder(headingOf(garage_->rotation(v, 1) * kForward) - player_->yaw(), 6.2831853f);
        player_->look(off * ease, (-0.20f - player_->pitch()) * ease * 0.5f);
    }
    if (m.cannon && (in.throwIt || in.use) && clock_ > nextShot_) {
        const Camera c = player_->gaze(1);
        const glm::vec3 from = garage_->place(v, m.mouth, 1) + garage_->rotation(v, 1) * glm::angleAxis(v.aim, glm::vec3(0, 1, 0)) * glm::angleAxis(v.rise, glm::vec3(0, 0, 1)) * glm::vec3(5.6f, 0, 0);
        const auto hit = physics_->probe(c.pos + c.forward * 2.0f, c.forward, 220, v.frame);
        const glm::vec3 dir = glm::normalize((hit ? hit->point : c.pos + c.forward * 220.0f) - from);
        arsenal_->shell(from, dir, 7 * arsenal_->power, 120);
        effects_.flash(from, 1.6f);
        for (int k = 0; k < 6; ++k) effects_.smoke(from + dir * (0.4f * static_cast<float>(k)), dir * 5.0f, 0.7f, {0.45f, 0.43f, 0.40f, 0.5f}, 1.4f);
        shake_ = std::max(shake_, 0.5f);
        nextShot_ = clock_ + 1.1f;
    }
    if (v.model->rockets && (in.throwIt || in.use)) {
        const Camera c = player_->gaze(1);
        const glm::vec3 from = garage_->place(v, m.fly == Fly::No ? kMouth : glm::vec3(m.nose.x + 0.6f, m.nose.y - 0.3f, 0), 1);
        const auto hit = physics_->probe(c.pos + c.forward * 2.0f, c.forward, 150, v.frame);
        const glm::vec3 dir = glm::normalize((hit ? hit->point : c.pos + c.forward * 150.0f) - from);
        arsenal_->setAim(from + dir * 1.5f);
        arsenal_->press(Tool::Rocket, {from + dir * 1.2f, dir, from + dir * 1.2f});
    }
}

void App::seat() {
    if (const ObjectId f = boardSoon_; f != kNoObject && !garage_->driven() && physics_->get(f) && physics_->get(f)->desc.dynamic) {
        boardSoon_ = kNoObject;
        const Garage::Where where = std::exchange(broughtTo_, Garage::Where::Here);
        if (!board(f) || where == Garage::Where::Here) return;
        if (where == Garage::Where::Air) garage_->launch();
        const std::string name = garage_->driven()->model->name;
        say(name + (where == Garage::Where::Air ? ". The runways are ruined, so you are in the air already" : where == Garage::Where::Harbour ? ", in the harbour.  {W}  goes, {E}  gets out"
                    : where == Garage::Where::Base ? ", on the runway of the base. Hold  {W}  and look up" : ", on the runway of the airport. Hold  {W}  and look up"));
        return;
    }
    if (const auto at = garage_->takeWreck()) {
        player_->dismount();
        player_->teleport(*at + glm::vec3(0, 1.2f, 0), player_->yaw(), 0);
        player_->setView(onFootView_);
        say("It blew up. Press  {Q}  and Vehicles for a new one");
    }
    const Garage::Vehicle* v = garage_->driven();
    if (!v) return;
    const Object& o = physics_->objects()[v->frame];
    const glm::vec3 base = v->model->pieces[0].at;
    player_->mount({{o.prev.pos, glm::normalize(o.prev.rot * v->turn)}, {o.curr.pos, glm::normalize(o.curr.rot * v->turn)}, v->model->eye - base, v->model->back, v->model->up - base.y});
}

// Exhaust flames of the boost, dust from the wheels, and smoke from a vehicle that will not last much longer.
void App::showDriving(float dt) {
    if (dt <= 0) return;
    if (const auto at = garage_->takeBoom()) {
        sound_.play(Snd::Blast, *at, 1.5f, 0.75f, 300);
        sound_.play(Snd::Thunder, *at, 1.3f, 0.8f, 300);
        shake_ = std::max(shake_, 1.0f);
        say("Sonic boom! Faster than sound. Fly low past buildings and their windows burst");
    }
    static uint32_t seed = 21;
    auto random = [&](float a, float b) { seed = seed * 1664525u + 1013904223u; return a + (b - a) * static_cast<float>(seed >> 8) / 16777216.0f; };
    auto times = [&](float rate) { const float n = rate * dt; return static_cast<int>(n) + (random(0, 1) < n - std::floor(n)); };
    for (const Garage::Vehicle& v : garage_->vehicles()) {
        if (!physics_->get(v.frame) || glm::distance(physics_->objects()[v.frame].curr.pos, player_->eye(1)) > 90) continue;
        const VehicleModel& m = *v.model;
        const glm::vec3 ahead = garage_->rotation(v, 1) * kForward;
        const bool on = &v == garage_->driven();
        if (on && v.boosting) for (float z : {-0.45f, 0.45f}) for (int k = times(34); k > 0; --k) effects_.flame(garage_->place(v, {-m.nose.x - 0.1f, m.pieces[0].at.y, z}, 1), ahead * -7.0f, 0.26f);
        const float fast = std::abs(garage_->speed(v));
        if (on && v.grounded && fast > 4) for (int k = times(std::min(22.0f, fast)); k > 0; --k)
            effects_.smoke(garage_->place(v, {-m.nose.x * 0.7f, 0.15f, random(-1, 1) * m.face.x}, 1), glm::vec3(random(-0.6f, 0.6f), 0.5f, random(-0.6f, 0.6f)) + ahead * 1.0f, 0.35f, {0.55f, 0.52f, 0.47f, 0.14f}, 1.0f);
        if (const float left = garage_->health(v); left < 0.5f)
            for (int k = times(left < 0.2f ? 26.0f : 10.0f); k > 0; --k) effects_.smoke(garage_->place(v, {m.nose.x * 0.6f, m.nose.y + 0.3f, random(-0.4f, 0.4f)}, 1), {random(-0.3f, 0.3f), 1.6f, random(-0.3f, 0.3f)}, 0.4f, left < 0.2f ? glm::vec4(0.03f, 0.03f, 0.03f, 0.6f) : glm::vec4(0.35f, 0.35f, 0.35f, 0.35f), 1.6f);
    }
}

constexpr float kDull = 21, kGloss = 22;                    // army paint and machine paint, see forward.frag
// The flame of an afterburner, and the white cone of a jet at the speed of sound. Both belong to the jet, so they are not left behind like smoke.
void App::drawJets(std::vector<Dust>& dust, const std::vector<Garage::Vehicle>& all, const std::vector<Object>& objects, glm::vec3 eye, float alpha, float time) const {
    for (const Garage::Vehicle& v : all) {
        if (!v.model->burn || v.frame >= objects.size() || !objects[v.frame].alive || glm::distance(objects[v.frame].curr.pos, eye) > 400) continue;
        const Object& o = objects[v.frame];
        const glm::quat q = glm::slerp(o.prev.rot, o.curr.rot, alpha) * v.turn;
        const glm::vec3 root = glm::mix(o.prev.pos, o.curr.pos, alpha) - q * v.model->pieces[0].at;
        auto noise = [&](int k) { const float x = std::sin(static_cast<float>(k) * 78.233f + std::floor(time * 30) * 12.9898f) * 43758.547f; return x - std::floor(x); };
        if (v.burner > 0.05f) for (int k = 0; k < 14; ++k) {
            const float t = (static_cast<float>(k) + noise(k)) / 14, long_ = 5.5f * v.burner;
            const glm::vec3 hot = glm::mix(glm::vec3(3.2f, 2.6f, 2.4f), glm::vec3(3.0f, 0.9f, 0.15f), std::min(1.0f, t * 1.6f));
            dust.push_back({root + q * glm::vec3(-5.0f - t * long_, 1.70f + 0.08f * (noise(k + 20) - 0.5f), 0.08f * (noise(k + 40) - 0.5f)), 0.75f * (1 - 0.7f * t), {hot, 0.75f * (1 - t) * v.burner}, noise(k + 60) * 6.28f});
        }
        const float mach = v.cruise / Garage::kSound, near = 1 - std::abs(mach - 1.0f) / 0.09f;
        if (near > 0) for (int ring = 0; ring < 7; ++ring) for (int k = 0; k < 6 + 3 * ring; ++k) {
            const float back = static_cast<float>(ring) / 6, a = (static_cast<float>(k) + 0.5f * static_cast<float>(ring % 2)) / static_cast<float>(6 + 3 * ring) * 6.2832f, r = 0.9f + 4.3f * back;
            const int seed = ring * 40 + k;
            dust.push_back({root + q * glm::vec3(1.6f - 3.6f * back, 1.7f + std::sin(a) * r, std::cos(a) * r), 1.6f + 0.8f * back + 0.5f * noise(seed), {0.93f, 0.96f, 1.0f, 0.22f * std::min(1.0f, near * 1.6f) * (1 - 0.35f * back)}, noise(seed + 9) * 6.28f});
        }
    }
}

void App::drawVehicles(std::vector<DrawItem>& out, const std::vector<Garage::Vehicle>& all, const std::vector<Object>& objects, glm::vec3 eye, float alpha) const {
    auto item = [&](MeshId mesh, glm::vec3 pos, glm::quat rot, glm::vec3 size, glm::vec3 tint, Surface s, float metallic = 0) {
        DrawItem d;
        d.mesh = mesh;
        d.pos = pos;
        d.rot = rot;
        d.size = size;
        d.tint = tint;
        d.surface = static_cast<int>(s);
        d.metallic = metallic;
        if (mesh == MeshId::SoftBox) d.bevel = std::min({size.x, size.y, size.z}) * 0.2f;
        out.push_back(d);
    };
    // A shaped part of a machine (render/airframe.h). The roughness is the word for its paint, see forward.frag.
    auto part = [&](MachinePart p, glm::vec3 pos, glm::quat rot, glm::vec3 size, glm::vec3 tint, Surface s, float word = 0) {
        item(MeshId::Box, pos, rot, size, tint, s);
        out.back().cell = machineCell(p);
        out.back().bevel = 0;
        if (word > 0) out.back().roughness = word;
    };
    const glm::vec3 black(0.045f);
    const glm::quat flat = glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0));                 // a cylinder lying across the vehicle
    const glm::vec3 metal(0.50f);
    for (const Garage::Vehicle& v : all) {
        if (v.frame >= objects.size() || !objects[v.frame].alive) continue;
        const Object& frame = objects[v.frame];
        const VehicleModel& m = *v.model;
        const glm::quat q = glm::slerp(frame.prev.rot, frame.curr.rot, alpha) * v.turn;
        const float far = glm::distance(frame.curr.pos, eye);
        if (far > (m.fly != VehicleModel::Fly::No || m.crane ? 420.0f : 180.0f)) continue;
        auto spot = [&](glm::vec3 at) { return glm::mix(frame.prev.pos, frame.curr.pos, alpha) + q * (at - m.pieces[0].at); };
        for (size_t i = 0; i < m.wheels.size(); ++i) {
            const auto& w = m.wheels[i];
            const auto& s = v.wheels[i];
            const glm::vec3 at = w.at - glm::vec3(0, glm::mix(s.before, s.drop, alpha), 0);
            const glm::quat r = q * (w.steers ? glm::angleAxis(v.steer, glm::vec3(0, 1, 0)) : glm::quat(1, 0, 0, 0)) * glm::angleAxis(-s.spin, glm::vec3(0, 0, 1));
            const float d = w.radius * 2;
            if (m.tracks) {
                const glm::quat along = r * glm::angleAxis(1.5707963f, glm::vec3(0, 1, 0));
                part(MachinePart::Rubber, spot(at), along, {w.wide * 0.86f, d * 0.94f, d * 0.94f}, black * 0.8f, Surface::Trim);
                part(MachinePart::Disc, spot(at), along, {w.wide * 0.86f, d * 0.94f, d * 0.94f}, m.paint * 0.85f, Surface::Paint, kDull);
                continue;
            }
            item(MeshId::CarWheel, spot(at), r * flat, {d, w.wide, d}, glm::vec3(1), Surface::CarWheel);
        }
        if (m.tracks) {                                                                    // plates running round the wheels
            const float r = m.wheels[0].radius, x0 = m.wheels.back().at.x, x1 = m.wheels[0].at.x, straight = x1 - x0, round = 3.14159265f * r, all = 2 * (straight + round);
            const int plates = far > 60 ? 18 : 30;
            for (int k = 0; k < 2; ++k) for (int i = 0; i < plates; ++i) {
                float s = std::fmod(static_cast<float>(i) * all / static_cast<float>(plates) + v.run[k] * -1.0f, all);
                if (s < 0) s += all;
                glm::vec3 at(0, 0, std::abs(m.wheels[0].at.z) * (k ? 1.0f : -1.0f));
                float a = 0;
                if (s < straight) at += glm::vec3(x0 + s, 0.03f, 0);                                        // along the ground
                else if (s < straight + round) { a = (s - straight) / r; at += glm::vec3(x1 + std::sin(a) * r, r - std::cos(a) * r + 0.03f, 0); }
                else if (s < 2 * straight + round) { a = 3.14159265f; at += glm::vec3(x1 - (s - straight - round), 2 * r + 0.03f, 0); }
                else { a = 3.14159265f + (s - 2 * straight - round) / r; at += glm::vec3(x0 + std::sin(a) * r, r - std::cos(a) * r + 0.03f, 0); }
                part(MachinePart::Plate, spot(at), q * glm::angleAxis(a, glm::vec3(0, 0, 1)), {all / static_cast<float>(plates) * 0.90f, 0.075f, m.wheels[0].wide}, glm::vec3(0.085f, 0.078f, 0.07f), Surface::Trim);
            }
        }
        if (m.fly == VehicleModel::Fly::Rotor) {
            const glm::vec3 hub = spot(m.mouth), tail = spot({-6.9f, 2.95f, -0.16f});
            item(MeshId::Cylinder, hub - q * glm::vec3(0, 0.12f, 0), q, {0.24f, 0.5f, 0.24f}, metal * 0.4f, Surface::PaintedSmooth);
            for (int k = 0; k < 4; ++k) {
                const float a = v.rotor + 1.5707963f * static_cast<float>(k);
                const glm::quat r = q * glm::angleAxis(a, glm::vec3(0, 1, 0)) * glm::angleAxis(0.05f * v.power - 0.03f * (1 - v.power), glm::vec3(0, 0, 1));
                item(MeshId::Box, hub + r * glm::vec3(2.7f, 0.12f, 0), r, {5.2f, 0.05f, 0.30f}, glm::vec3(0.05f), Surface::PaintedSmooth);
            }
            for (int k = 0; k < 2; ++k) item(MeshId::Box, tail, q * glm::angleAxis(v.rotor * 2 + 1.5707963f * static_cast<float>(k), glm::vec3(0, 0, 1)), {1.7f, 0.14f, 0.04f}, glm::vec3(0.05f), Surface::PaintedSmooth);
        }
        if (m.cannon) {                                      // the turret and its gun
            const glm::quat r = q * glm::angleAxis(v.aim, glm::vec3(0, 1, 0)), g = r * glm::angleAxis(v.rise, glm::vec3(0, 0, 1));
            const glm::vec3 at = spot(m.mouth);
            part(MachinePart::Turret, at, r, glm::vec3(1), m.paint, Surface::Paint, kDull);
            part(MachinePart::TurretDark, at, r, glm::vec3(1), black, Surface::Trim);
            part(MachinePart::Gun, at, g, glm::vec3(1), m.paint * 0.92f, Surface::Paint, kDull);
            part(MachinePart::GunDark, at, g, glm::vec3(1), black, Surface::Trim);
            item(MeshId::Cylinder, at + r * glm::vec3(-1.2f, 1.1f, -0.8f), r, {0.03f, 1.6f, 0.03f}, glm::vec3(0.05f), Surface::PaintedSmooth);
        }
        if (m.crane) {                                       // what stands on the turntable: cab, engine, boom
            const glm::quat r = q * glm::angleAxis(v.aim, glm::vec3(0, 1, 0));
            const glm::vec3 at = spot(m.mouth), tip = at + r * Garage::boom(), foot = at + r * glm::vec3(1.0f, 0.4f, 0), up = glm::normalize(tip - foot);
            part(MachinePart::House, at, r, glm::vec3(1), m.paint, Surface::Paint, kGloss);
            part(MachinePart::HouseDark, at, r, glm::vec3(1), black, Surface::Trim);
            part(MachinePart::HouseGlass, at, r, glm::vec3(1), glm::vec3(0.012f, 0.016f, 0.02f), Surface::Paint, kGloss);
            const float len = glm::distance(tip, foot);
            const glm::quat b = r * glm::angleAxis(std::atan2(Garage::boom().y - 0.4f, Garage::boom().x - 1.0f), glm::vec3(0, 0, 1));
            for (float y : {-0.35f, 0.35f}) for (float z : {-0.35f, 0.35f}) item(MeshId::Box, (tip + foot) * 0.5f + b * glm::vec3(0, y, z), b, {len, 0.11f, 0.11f}, m.paint, Surface::PaintedSmooth);
            const int bars = far > 70 ? 6 : 12;
            for (int k = 0; k < bars; ++k) for (float z : {-0.35f, 0.35f})
                item(MeshId::Box, foot + up * (len * (static_cast<float>(k) + 0.5f) / static_cast<float>(bars)) + b * glm::vec3(0, 0, z), b * glm::angleAxis(k % 2 ? 0.62f : -0.62f, glm::vec3(0, 0, 1)), {1.3f, 0.06f, 0.06f}, m.paint * 0.8f, Surface::PaintedSmooth);
            item(MeshId::Cylinder, tip, b * flat, {0.7f, 0.25f, 0.7f}, glm::vec3(0.08f), Surface::PaintedSmooth);
            const glm::vec3 mast = at + r * glm::vec3(-2.2f, 3.4f, 0);                     // cables that hold the boom
            for (float z : {-0.6f, 0.6f}) for (auto [p0, p1] : {std::pair{at + r * glm::vec3(-2.2f, 1.2f, z), mast}, {mast, tip}})
                item(MeshId::Cylinder, (p0 + p1) * 0.5f, glm::rotation(glm::vec3(0, 1, 0), glm::normalize(p1 - p0)), {p1 == tip ? 0.05f : 0.13f, glm::distance(p0, p1), p1 == tip ? 0.05f : 0.13f}, p1 == tip ? glm::vec3(0.10f) : m.paint, Surface::PaintedSmooth);
        }
        if (m.rockets && m.fly == VehicleModel::Fly::No) {
            glm::vec3 dir = q * kForward;
            if (&v == garage_->driven()) dir = player_->gaze(alpha).forward;
            const glm::quat r = facing(dir);
            const glm::vec3 at = spot(kMouth);
            item(MeshId::SoftBox, at, r, {1.0f, 0.42f, 0.86f}, m.paint * 1.2f, Surface::PaintedSmooth);
            for (float y : {-0.10f, 0.10f}) for (float z : {-0.28f, 0.0f, 0.28f}) item(MeshId::Cylinder, at + r * glm::vec3(0.45f, y, z), r * glm::angleAxis(1.5707963f, glm::vec3(0, 0, 1)), {0.17f, 1.0f, 0.17f}, glm::vec3(0.05f), Surface::PaintedSmooth);
        }
    }
}

void App::drawDriving() {
    const Garage::Vehicle& v = *garage_->driven();
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const ImVec2 a(24, sz.y - 132), b(304, sz.y - 24);
    d->AddRectFilled(a, b, col(kPanel, 0.80f), 8);
    d->AddRectFilled({a.x, a.y + 10}, {a.x + 3, b.y - 10}, col(kAccent), 2);
    d->AddText(font_, 18, {a.x + 18, a.y + 12}, col(kInk), v.model->name);
    char speed[32];
    std::snprintf(speed, sizeof speed, "%.0f", static_cast<double>(std::abs(garage_->speed(v)) * 3.6f));
    const float w = font_->CalcTextSizeA(38, 9999, 0, speed).x;
    d->AddText(font_, 38, {b.x - 58 - w, a.y + 6}, col(kInk), speed);
    d->AddText(font_, 14, {b.x - 50, a.y + 26}, col(kQuiet), "km/h");
    const float left = garage_->health(v);
    d->AddText(font_, 14, {a.x + 18, a.y + 48}, col(kQuiet), "Condition");
    d->AddRectFilled({a.x + 92, a.y + 53}, {b.x - 18, a.y + 60}, col(kInk, 0.14f), 3);
    d->AddRectFilled({a.x + 92, a.y + 53}, {a.x + 92 + (b.x - 18 - a.x - 92) * left, a.y + 60}, left > 0.35f ? col(kAccent) : IM_COL32(230, 40, 30, 255), 3);
    using Fly = VehicleModel::Fly;
    const VehicleModel& m = *v.model;
    const bool up = m.fly == Fly::Wings && v.cruise > 0;
    const char* keys = m.fly == Fly::Wings ? up ? m.burn > 0 ? "{W} {S} power  {Space} up  {Shift} afterburner" : "{W} more power  {S} less  {Space} up  {Shift} down" : "Hold {W}, then look up to take off" : m.fly == Fly::Rotor ? "{Space} up  |  {Shift} down  |  Click rocket"
                     : m.crane ? "Click  push the ball   |   {R}  cable" : m.cannon ? "Click  fire   |   {Shift}  boost" : m.rockets ? "Click  rocket   |   {Shift}  boost" : "{Shift}  boost   |   {Space}  brake";
    d->AddText(font_, 14, {a.x + 18, a.y + (up ? 84.0f : 76.0f)}, col(kQuiet), keys::word(keys).c_str());
    const ImVec2 mid(sz.x * 0.5f, sz.y * 0.5f);
    if (m.armed() || up) d->AddCircle(mid, 9, col(kInk, 0.9f), 28, 1.6f);
    if (m.fly != Fly::No) {                                  // how high, and what the bombs are doing
        char h[96];
        const bool ready = disasters_->armed();
        std::snprintf(h, sizeof h, m.nukes ? "%.0f m up   |   Nuclear bomb: %s" : "%.0f m up", static_cast<double>(std::max(0.0f, garage_->height(v))), !ready ? "getting ready" : m.rockets ? keys::word("{R}").c_str() : "Click");
        const ImVec2 t = font_->CalcTextSizeA(17, 9999, 0, h);
        d->AddRectFilled({mid.x - t.x * 0.5f - 14, sz.y - 62}, {mid.x + t.x * 0.5f + 14, sz.y - 28}, col(kPanel, 0.75f), 7);
        d->AddText(font_, 17, {mid.x - t.x * 0.5f, sz.y - 54}, m.nukes && ready ? col(kAccent) : col(kInk), h);
        if (up) {                                            // its engines, beside the speed
            d->AddText(font_, 14, {a.x + 18, a.y + 62}, col(kQuiet), "Power");
            d->AddRectFilled({a.x + 92, a.y + 67}, {b.x - 18, a.y + 74}, col(kInk, 0.14f), 3);
            d->AddRectFilled({a.x + 92, a.y + 67}, {a.x + 92 + (b.x - 18 - a.x - 92) * v.throttle, a.y + 74}, col(kInk, 0.75f), 3);
        }
        if (up && m.burn > 0 && v.cruise > m.topSpeed * 1.05f) {
            char mach[32];
            std::snprintf(mach, sizeof mach, "Mach %.2f", static_cast<double>(v.cruise / Garage::kSound));
            centred(d, font_, 26, {mid.x, sz.y * 0.11f}, v.super ? col(kAccent) : col(kInk), mach);
        }
        if (up && v.stalling) centred(d, font_, 20, {mid.x, sz.y * 0.30f}, IM_COL32(255, 90, 60, 255), keys::word("Too slow, it is falling: nose down and hold {W}").c_str());
        else if (up && v.cruise < m.lift * 1.1f) centred(d, font_, 16, {mid.x, sz.y - 92}, col(kInk), "Slow enough to land. Look down gently over the runway");
    }
}

// A ring on the ground under the place where a bomb dropped now would hit.
void App::drawAim(std::vector<DrawItem>& out) const {
    const Garage::Vehicle& v = *garage_->driven();
    if (!v.model->nukes || !disasters_->armed() || garage_->height(v) < 8) return;
    const auto at = disasters_->fallsTo(garage_->place(v, v.model->mouth - glm::vec3(0, 0.9f, 0), alpha_), garage_->velocity(v));
    if (!at) return;
    for (int i = 0; i < 36; ++i) {
        const float a = 6.2831853f / 36 * static_cast<float>(i);
        for (float r : {5.0f, Disasters::kFireball}) {
            DrawItem d;
            d.pos = *at + glm::vec3(std::cos(a) * r, 0.5f, std::sin(a) * r);
            d.rot = glm::angleAxis(-a, glm::vec3(0, 1, 0));
            d.size = {r * 0.07f, 0.12f, r * 0.12f};
            d.surface = static_cast<int>(Surface::PaintedSmooth);
            d.tint = {1.0f, 0.25f, 0.05f};
            d.glow = 5;
            out.push_back(d);
        }
    }
}
} // namespace fr
