// What the game sounds like: listens to what happened since the last frame and hands it to the mixer in src/audio.
#include "game/app.h"
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
Snd breaking(MaterialId m) {
    switch (m) {
    case MaterialId::Brick: return Snd::Brick;
    case MaterialId::Wood: return Snd::Wood;
    case MaterialId::Steel: return Snd::Steel;
    case MaterialId::Glass: return Snd::Glass;
    case MaterialId::Plastic: case MaterialId::Rubber: return Snd::Soft;
    default: return Snd::Concrete;
    }
}
Snd knocking(MaterialId m) {
    switch (m) {
    case MaterialId::Wood: return Snd::KnockWood;
    case MaterialId::Steel: return Snd::KnockSteel;
    case MaterialId::Glass: return Snd::KnockGlass;
    case MaterialId::Plastic: case MaterialId::Rubber: return Snd::Soft;
    default: return Snd::KnockStone;
    }
}
Snd shot(Tool t) {
    switch (t) {
    case Tool::Scatter: return Snd::Scatter;
    case Tool::Rifle: return Snd::Rifle;
    case Tool::Rotary: return Snd::Rotary;
    case Tool::Cannon: return Snd::Cannon;
    case Tool::Rocket: return Snd::Launch;
    case Tool::Grenade: case Tool::Pipe: return Snd::Swish;
    default: return Snd::Click;
    }
}
} // namespace

void App::hear(float dt) {
    const Camera cam = player_->camera(alpha_, 1.2f);
    const glm::vec3 me = player_->eye(1);
    sound_.volume = user_.volume;
    sound_.muted = user_.muted;
    sound_.listen(cam.pos, cam.rot * glm::vec3(1, 0, 0), slow_ ? 0.5f : 1.0f);

    // Things breaking, knocking and bending. A big piece sounds deeper and carries further.
    float falling = 0;
    for (const Noise& n : destruction_->takeNoises()) {
        const float far = glm::distance(n.at, cam.pos);
        if (n.kind == Noise::Break) {
            const float big = std::cbrt(std::clamp(n.size, 1e-4f, 4.0f));                  // the side of a cube of it, metres
            const bool glass = n.mat == MaterialId::Glass;
            sound_.play(breaking(n.mat), n.at, glass ? 0.40f : 0.25f + 0.60f * big, glass ? 1.0f : 1.25f - 0.40f * big, 9 + 9 * big);
            falling += big * big / (1 + far * far / 900);
        } else if (n.kind == Noise::Knock) {
            const float hard = std::clamp(std::log10(std::max(n.size, 4.0f) / 4) / 4, 0.0f, 1.0f);   // 4 joules can just be heard, 40 kilojoules are as loud as it gets
            sound_.play(knocking(n.mat), n.at, 0.06f + 0.62f * hard, 1.25f - 0.45f * hard, 5 + 9 * hard);
            falling += 0.06f * hard * hard / (1 + far * far / 900);
        } else sound_.play(Snd::Groan, n.at, std::clamp(0.12f + n.size / 60000, 0.0f, 0.5f), 1.0f, 12);
    }
    // Hundreds of pieces coming down run together into one long rumble.
    rumble_ = std::min(1.0f, rumble_ * std::exp(-dt * 0.9f) + falling * 0.045f);
    if (rumble_ > 0.02f) sound_.hum(Loop::Rumble, rumble_ * 0.85f, 0.85f + 0.3f * rumble_);

    for (const auto& b : heardBlasts_) {
        const float size = std::cbrt(b.kg);
        sound_.play(Snd::Blast, b.at, 0.75f + 0.22f * size, 1.30f - 0.18f * std::min(size, 3.0f), 26 * size);
    }
    heardBlasts_.clear();

    // Tools
    for (Tool t : arsenal_->takeShots()) {
        if (garage_->driven() || t == Tool::Rocket) sound_.play(Snd::Launch, me, 0.55f);
        else sound_.here(shot(t), t == Tool::Rotary ? 0.42f : t == Tool::Rifle || t == Tool::Scatter || t == Tool::Cannon ? 0.75f : 0.5f);
        if (t == Tool::Strike) sound_.here(Snd::Whistle, 0.35f);
    }
    if (breaker_->swing() > swing_ + 0.5f) sound_.here(Snd::Swish, 0.45f);
    swing_ = breaker_->swing();
    if (breaker_->placed() > placed_) sound_.here(Snd::Click, 0.6f);
    placed_ = breaker_->placed();
    const bool busy = !menu_ && !garage_->driven();
    if (arsenal_->chip()) sound_.hum(Loop::Drill, 0.5f);
    if (arsenal_->beam()) sound_.hum(Loop::Laser, 0.30f);
    if (arsenal_->spray()) sound_.hum(Loop::Torch, 0.45f, tool_ == Tool::Flame ? 0.85f : 1.35f);
    if (busy && breaker_->spark()) sound_.hum(Loop::Cutter, 0.38f, 0.9f + 0.2f * breaker_->cutting());
    if (arsenal_->reeling()) for (const auto& c : arsenal_->cables()) sound_.hum(Loop::Winch, arsenal_->spot(c.a), 0.45f, c.strain > 0 ? 0.8f : 1.1f);
    for (const auto& b : arsenal_->boosters()) if (b.left > 0) sound_.hum(Loop::Booster, arsenal_->spot(b.on), 0.75f, 1, 14);
    for (const auto& r : arsenal_->rockets()) if (!r.bomb) sound_.hum(Loop::Booster, r.pos, 0.6f, 1.25f, 10);
    for (const auto& t : arsenal_->timers()) if (const Object* o = physics_->get(t.id); o && !t.touch) {
        const float gap = t.left > 1.5f ? 1.0f : 0.25f;                                    // faster just before it goes off
        if (std::floor(t.left / gap) != std::floor((t.left + dt) / gap)) sound_.play(Snd::Beep, o->curr.pos, 0.5f, 1, 12);
    }
    const int standing = destruction_->standing();
    if (mender_->beam() && standing > standing_) sound_.play(Snd::Mend, *mender_->beam(), 0.5f, 0.9f + 0.05f * static_cast<float>(standing % 7));
    standing_ = standing;

    const auto& flames = fire_->flames();
    if (!flames.empty()) {
        const Fire::Flame* near = &flames[0];
        for (const auto& f : flames) if (glm::distance(f.at, cam.pos) < glm::distance(near->at, cam.pos)) near = &f;
        sound_.hum(Loop::Fire, near->at, std::min(0.9f, 0.35f + 0.02f * static_cast<float>(flames.size())), 1, 8);
    }

    // On foot
    const glm::vec3 v = player_->velocity();
    if (!garage_->driven()) {
        const bool ground = player_->onGround();
        const bool left = player_->stride() < 3.1415927f;
        const bool landed = ground && fell_ < -3.5f;
        if (ground && (left != leftFoot_ || landed) && glm::length(glm::vec2(v.x, v.z)) + (landed ? 9.0f : 0.0f) > 0.8f) {
            const auto floor = physics_->raycast(player_->feet(1) + glm::vec3(0, 0.3f, 0), {0, -1, 0}, 0.8f);
            const Object* o = floor ? physics_->get(floor->object) : nullptr;
            const bool soft = o && (o->desc.surface == static_cast<int>(Surface::Dirt) || o->desc.surface == static_cast<int>(Surface::Snow));
            sound_.here(soft ? Snd::StepSoft : o && o->desc.mat == MaterialId::Steel ? Snd::KnockSteel : o && o->desc.mat == MaterialId::Wood ? Snd::KnockWood : Snd::Step,
                        landed ? std::min(0.7f, -fell_ * 0.06f) : player_->crouching() ? 0.08f : 0.13f + 0.012f * glm::length(v), landed ? 0.8f : 1.0f);
        }
        leftFoot_ = left;
        fell_ = ground ? 0 : v.y;
    }
    // Driving: a car changes gear, a heavy engine turns slowly and does not.
    else {
        const Garage::Vehicle& d = *garage_->driven();
        const float fast = std::abs(garage_->speed(d)), share = fast / d.model->topSpeed, gas = d.cruise > 0 ? d.throttle : std::abs(garage_->input.gas);
        const bool light = d.model == &vehicleModel(VehicleKind::Racer) || d.model == &vehicleModel(VehicleKind::Car) || d.model == &vehicleModel(VehicleKind::PoliceCar);
        const float gears = std::min(share, 1.4f) * 4, gear = std::min(std::floor(gears), 4.0f);
        const float turns = light ? 0.62f + 0.55f * (gears - gear) + 0.17f * gear : 0.70f + 0.62f * std::min(share, 1.4f);
        const float idle = d.model->tracks ? 0.12f * std::abs(garage_->input.steer) : 0;
        engine_ += (turns + 0.14f * gas + idle - engine_) * std::min(1.0f, dt * 7);
        if (d.model->fly == VehicleModel::Fly::Rotor) {      // the beat of the blades
            sound_.hum(Loop::Drill, 0.30f * d.power, 0.35f + 0.25f * d.power);
            sound_.hum(Loop::Booster, 0.16f * d.power, 0.55f + 0.004f * fast);
        } else if (d.model->fly == VehicleModel::Fly::Wings) {
            sound_.hum(Loop::Booster, 0.12f + 0.34f * d.power * (0.4f + 0.6f * std::min(1.0f, share + gas * 0.4f)), 0.75f + 0.8f * std::min(share, 1.5f));
            sound_.hum(Loop::Wind, 0.12f + 0.35f * std::min(share, 1.6f), 0.9f + 0.5f * std::min(share, 1.6f));
            if (d.burner > 0.05f) sound_.hum(Loop::Rumble, 0.45f * d.burner, 1.3f);
        } else sound_.hum(light ? Loop::Engine : Loop::Diesel, 0.26f + 0.20f * gas + (d.boosting ? 0.10f : 0.0f), engine_ * (d.model == &vehicleModel(VehicleKind::Racer) ? 1.2f : 1.0f));
        if (d.model->tracks) { const float run = std::max(fast, std::abs(garage_->input.steer) * 2.0f); if (run > 0.4f) sound_.hum(Loop::Tracks, std::min(0.35f, 0.12f + run * 0.03f), 0.5f + run * 0.12f); }
        else if (d.model->fly == VehicleModel::Fly::No && garage_->input.brake && fast > 5 && d.grounded) sound_.hum(Loop::Skid, std::min(0.35f, fast * 0.02f), 0.9f + fast * 0.01f);
        if (fast > 8 && d.model->fly == VehicleModel::Fly::No) sound_.hum(Loop::Wind, std::min(0.22f, (fast - 8) * 0.009f), 1.1f);
        const bool siren = d.model == &vehicleModel(VehicleKind::PoliceCar) || d.model == &vehicleModel(VehicleKind::Ambulance) || d.model == &vehicleModel(VehicleKind::FireTruck);
        if (d.boosting && siren) sound_.hum(Loop::Siren, 0.30f);
        else if (d.boosting) sound_.hum(Loop::Booster, 0.28f, 1.2f);
    }

    // The place itself: traffic far away in the city, wind high up and while falling
    const float high = glm::smoothstep(6.0f, 90.0f, cam.pos.y), city = glm::smoothstep(40.0f, 130.0f, cam.pos.x) * glm::smoothstep(-200.0f, -90.0f, cam.pos.z), night = glm::smoothstep(0.10f, -0.05f, sunDirection().y);
    sound_.hum(Loop::City, (0.07f + 0.13f * city) * (1 - 0.6f * high) * (1 - 0.45f * night));
    sound_.hum(Loop::Wind, 0.035f + 0.30f * high + std::clamp((-v.y - 8) * 0.02f, 0.0f, 0.4f), 0.85f + 0.3f * high);

    // Weather. Under a roof the rain is only a murmur. Thunder arrives a while after the light.
    if ((lookUp_ -= dt) <= 0) { lookUp_ = 0.3f; roofed_ = garage_->driven() ? 0.5f : weather_->open(cam.pos) ? 0.0f : 1.0f; }
    under_ += (roofed_ - under_) * std::min(1.0f, dt * 5);
    const Weather::State sky = weather_->here(cam.pos);
    if (sky.rain > 0.02f) sound_.hum(Loop::Rain, sky.rain * 0.42f * (1 - 0.65f * under_), 1 - 0.25f * under_);
    if (sky.wind > 6) sound_.hum(Loop::Wind, std::min(0.45f, (glm::length(weather_->wind(cam.pos)) - 5) * 0.018f) * (1 - 0.5f * under_), 0.8f + sky.wind * 0.012f);
    for (const auto& b : weather_->takeBolts()) thunder_.push_back({b.at, glm::distance(b.at, cam.pos) / 340, b.near});
    for (auto& t : thunder_) if ((t.wait -= dt) <= 0) sound_.play(Snd::Thunder, t.at, t.near ? 1.0f : 0.8f, t.near ? 1.0f : 0.72f, 150);
    std::erase_if(thunder_, [](const auto& t) { return t.wait <= 0; });

    hearDisasters();
    hearSlides();

    // The harbour, things falling into the water, and the church bell
    if (const float sea = glm::smoothstep(80.0f, 165.0f, cam.pos.z) * glm::smoothstep(60.0f, 110.0f, cam.pos.x) * glm::smoothstep(400.0f, 330.0f, cam.pos.x); sea > 0.02f) sound_.hum(Loop::Waves, 0.22f * sea * (1 - 0.6f * high));
    for (const Water::Splash& s : splashes_) sound_.play(Snd::Splash, s.at, std::min(0.9f, 0.25f + 0.5f * s.size), 1.3f - 0.35f * std::min(s.size, 2.0f), 8 + 12 * s.size);
    splashes_.clear();
    if (const auto at = district_->takeRing()) sound_.play(Snd::Bell, *at, 1.0f, 1, 60);
    if (player_->swimming() && glm::length(v) > 0.8f && (stroke_ -= dt) <= 0) { stroke_ = 0.75f; sound_.here(Snd::Splash, 0.12f, 1.5f); }

    // News
    if (toasts_.size() > news_) sound_.here(Snd::Award, 0.6f);
    news_ = toasts_.size();
    if (board_ == Board::Result && !told_) sound_.here(result_.stars > 0 ? Snd::Award : Snd::Lost, 0.7f, result_.stars == 3 ? 1.12f : 1.0f);
    told_ = board_ == Board::Result;
    sound_.flush();
}

// After a rebuild or a jump to another place nothing of what happened before should be heard.
void App::hush() {
    destruction_->takeNoises();
    arsenal_->takeShots();
    heardBlasts_.clear();
    weather_->takeBolts();
    thunder_.clear();
    splashes_.clear();
    rumble_ = 0;
    standing_ = destruction_->standing();
    placed_ = breaker_->placed();
}
} // namespace fr
