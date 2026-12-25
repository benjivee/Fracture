// Getting in and out of vehicles, driving them, and how their wheels, tracks and launchers look.
#include "game/app.h"
#include "game/look.h"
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
        if (const ObjectId f = garage_->frameOf(hit->object); f != kNoObject && glm::distance(hit->point, now.eye) < (std::string_view(physics_->objects()[f].desc.name) == "Boat" ? 7.0f : 4.6f)) return f;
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
    say(std::string(garage_->driven()->model->name) + ".  E  gets out");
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
    const float yaw = player_->yaw();
    const glm::vec3 eye = player_->eye(1);
    // Facing the way the player looks: straight ahead when there is room, or else beside or behind the player.
    for (float side : {0.0f, 0.6f, -0.6f, 1.5f, -1.5f, 3.1f}) for (float far : {5.5f, 7.5f, 4.2f, 10.0f}) {
        const glm::vec3 to(-std::sin(yaw + side), 0, -std::cos(yaw + side));
        const auto floor = physics_->raycast(eye + to * far + glm::vec3(0, 0.5f, 0), {0, -1, 0}, 6);
        if (!floor || std::abs(floor->point.y - player_->feet(1).y) > 1.5f) continue;
        if (garage_->spawn(k, floor->point + glm::vec3(0, 0.05f, 0), yaw + 1.5707963f)) {
            whole_.resize(destruction_->sites().size());
            recount_ = 0;
            parkedCars_ = 0;                                 // an old one may have made room: not a wreck
            boardSoon_ = garage_->vehicles().back().frame;   // it needs one step of physics first
            return;
        }
    }
    say("No room for it here. Try an open spot");
}

// Four to begin with, at the city gate where the game starts.
void App::parkVehicles() {
    if (own_) return;                                        // challenges are done on foot
    garage_->spawn(VehicleKind::Racer, {114.5f, 0.02f, 29.6f}, 0);
    garage_->spawn(VehicleKind::Bulldozer, {107.5f, 0.02f, 35.0f}, 0);
    garage_->spawn(VehicleKind::RamTruck, {107.0f, 0.02f, 29.0f}, 0);
    garage_->spawn(VehicleKind::RocketTruck, {114.8f, 0.02f, 35.0f}, 0);
    whole_.resize(destruction_->sites().size());             // each one is a small site of its own
    recount_ = 0;
}

void App::driveInput(const Input& in, float dt) {
    const Garage::Vehicle& v = *garage_->driven();
    if (in.grab) { getOut(); return; }
    garage_->input = menu_ ? DriveInput{} : DriveInput{in.move.move.y, in.move.move.x, in.move.jump, in.move.sprint};
    if (in.turn) {
        if ((garage_->rotation(v, 1) * glm::vec3(0, 1, 0)).y < 0.7f) { garage_->upright(); say("Back on its wheels"); }
        else say("R  puts it back on its wheels after a roll");
    }
    if (v.over == 60) say("Press  R  to put it back on its wheels");
    // The camera swings round behind the vehicle, unless the player is looking about.
    if (in.look != glm::vec2(0)) lookedAt_ = clock_;
    const float fast = garage_->speed(v);
    if (clock_ - lookedAt_ > 0.9f && std::abs(fast) > 1.5f) {
        const float ease = 1 - std::exp(-2.6f * dt);
        const float off = std::remainder(headingOf(garage_->rotation(v, 1) * kForward) - player_->yaw(), 6.2831853f);
        player_->look(off * ease, (-0.20f - player_->pitch()) * ease * 0.5f);
    }
    if (v.model->rockets && (in.throwIt || in.use)) {
        const Camera c = player_->gaze(1);
        const glm::vec3 from = garage_->place(v, kMouth, 1);
        const auto hit = physics_->probe(c.pos + c.forward * 2.0f, c.forward, 150, v.frame);
        const glm::vec3 dir = glm::normalize((hit ? hit->point : c.pos + c.forward * 150.0f) - from);
        arsenal_->setAim(from + dir * 1.5f);
        arsenal_->press(Tool::Rocket, {from + dir * 1.2f, dir, from + dir * 1.2f});
    }
}

void App::seat() {
    if (const ObjectId f = boardSoon_; f != kNoObject && !garage_->driven() && physics_->get(f) && physics_->get(f)->desc.dynamic) { boardSoon_ = kNoObject; board(f); return; }
    if (const auto at = garage_->takeWreck()) {
        player_->dismount();
        player_->teleport(*at + glm::vec3(0, 1.2f, 0), player_->yaw(), 0);
        player_->setView(onFootView_);
        say("It blew up. Q has new ones");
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
    const glm::quat flat = glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0));                 // a cylinder lying across the vehicle
    const glm::vec3 rubber(0.055f), metal(0.50f);
    for (const Garage::Vehicle& v : all) {
        if (v.frame >= objects.size() || !objects[v.frame].alive) continue;
        const Object& frame = objects[v.frame];
        const VehicleModel& m = *v.model;
        const glm::quat q = glm::slerp(frame.prev.rot, frame.curr.rot, alpha) * v.turn;
        const float far = glm::distance(frame.curr.pos, eye);
        if (far > 180) continue;
        auto spot = [&](glm::vec3 at) { return glm::mix(frame.prev.pos, frame.curr.pos, alpha) + q * (at - m.pieces[0].at); };
        for (size_t i = 0; i < m.wheels.size(); ++i) {
            const auto& w = m.wheels[i];
            const auto& s = v.wheels[i];
            const glm::vec3 at = w.at - glm::vec3(0, glm::mix(s.before, s.drop, alpha), 0);
            const glm::quat r = q * (w.steers ? glm::angleAxis(v.steer, glm::vec3(0, 1, 0)) : glm::quat(1, 0, 0, 0)) * glm::angleAxis(-s.spin, glm::vec3(0, 0, 1));
            const float d = w.radius * 2, side = at.z > 0 ? 1.0f : -1.0f;
            if (m.tracks) { item(MeshId::Cylinder, spot(at), r * flat, {d * 0.86f, w.wide * 0.7f, d * 0.86f}, metal * 0.5f, Surface::PaintedSmooth); continue; }
            item(MeshId::Cylinder, spot(at), r * flat, {d, w.wide, d}, rubber, Surface::Plastic);
            if (far > 60) continue;
            const glm::vec3 face = spot(at) + r * glm::vec3(0, 0, side * w.wide * 0.5f);
            item(MeshId::Cylinder, face, r * flat, {d * 0.62f, 0.03f, d * 0.62f}, metal, Surface::Steel, 1);
            for (int k = 0; k < 3; ++k) item(MeshId::Box, face + r * glm::vec3(0, 0, side * 0.012f), r * glm::angleAxis(1.0472f * static_cast<float>(k), glm::vec3(0, 0, 1)), {d * 0.56f, d * 0.09f, 0.02f}, glm::vec3(0.10f), Surface::PaintedSmooth);
        }
        if (m.tracks) {                                                                    // plates running round the wheels
            const float r = m.wheels[0].radius, x0 = m.wheels.back().at.x, x1 = m.wheels[0].at.x, straight = x1 - x0, round = 3.14159265f * r, all = 2 * (straight + round);
            const int plates = far > 60 ? 18 : 30;
            for (int k = 0; k < 2; ++k) for (int i = 0; i < plates; ++i) {
                float s = std::fmod(static_cast<float>(i) * all / static_cast<float>(plates) + v.run[k] * -1.0f, all);
                if (s < 0) s += all;
                glm::vec3 at(0, 0, k ? m.wheels[0].wide * 0.5f + 0.73f : -(m.wheels[0].wide * 0.5f + 0.73f));
                float a = 0;
                if (s < straight) at += glm::vec3(x0 + s, 0.03f, 0);                                        // along the ground
                else if (s < straight + round) { a = (s - straight) / r; at += glm::vec3(x1 + std::sin(a) * r, r - std::cos(a) * r + 0.03f, 0); }
                else if (s < 2 * straight + round) { a = 3.14159265f; at += glm::vec3(x1 - (s - straight - round), 2 * r + 0.03f, 0); }
                else { a = 3.14159265f + (s - 2 * straight - round) / r; at += glm::vec3(x0 + std::sin(a) * r, r - std::cos(a) * r + 0.03f, 0); }
                item(MeshId::Box, spot(at), q * glm::angleAxis(a, glm::vec3(0, 0, 1)), {all / static_cast<float>(plates) * 0.86f, 0.07f, 0.52f}, glm::vec3(0.075f), Surface::PaintedSmooth);
            }
        }
        if (m.rockets) {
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
    d->AddText(font_, 14, {a.x + 18, a.y + 76}, col(kQuiet), v.model->rockets ? "Click  rocket   |   Shift  boost" : "Shift  boost   |   Space  brake");
    if (v.model->rockets) d->AddCircle({sz.x * 0.5f, sz.y * 0.5f}, 9, col(kInk, 0.9f), 28, 1.6f);
}
} // namespace fr
