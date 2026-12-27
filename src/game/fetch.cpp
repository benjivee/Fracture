// A new vehicle of any kind, wherever the player is and whatever is left of the last one.
#include "game/garage.h"
#include "game/water.h"
#include <algorithm>
#include <cmath>
#include <string_view>

namespace fr {
namespace {
constexpr float kPi = 3.1415927f;
// Runways, all of them towards +x. The planes that are parked at their beginnings stand behind these spots.
struct Strip { glm::vec3 from; float length; bool base; };
constexpr Strip kStrips[] = {{{-236, 0.02f, -481}, 215, true}, {{-236, 0.02f, -459}, 215, true}, {{412, 0.02f, -232}, 265, false}};
constexpr float kHalf = 11;                                  // of the width that has to be free
}

void Garage::drop(size_t i) {
    if (const ObjectId b = vehicles_[i].ball; b != kNoObject) destruction_.remove(b);
    for (ObjectId id : physics_.bodyMembers(vehicles_[i].frame)) destruction_.remove(id);
    vehicles_.erase(vehicles_.begin() + static_cast<std::ptrdiff_t>(i));
    if (driving_ > static_cast<int>(i)) --driving_;
}

// Clears away wrecks, empty vehicles and rubble. What stands fast stays.
void Garage::sweep(glm::vec3 lo, glm::vec3 hi) {
    for (const auto& [id, spot] : physics_.inside((lo + hi) * 0.5f, (hi - lo) * 0.5f, glm::quat(1, 0, 0, 0), kNoObject)) {
        const Object* o = physics_.get(id);
        if (!o || !o->desc.dynamic) continue;
        const std::vector<ObjectId> all = physics_.bodyMembers(id);
        const auto own = std::find_if(vehicles_.begin(), vehicles_.end(), [&](const Vehicle& v) { return v.ball == id || std::find(all.begin(), all.end(), v.frame) != all.end(); });
        if (own == vehicles_.end()) for (ObjectId part : all) destruction_.remove(part);
        else if (own - vehicles_.begin() != driving_) drop(static_cast<size_t>(own - vehicles_.begin()));
    }
}

// Whether a plane can take off from here: nothing in the way, no craters, no water.
bool Garage::clear(glm::vec3 from, float length) const {
    const glm::vec3 lo(from.x - 14, 0.35f, from.z - kHalf), hi(from.x + length, 7, from.z + kHalf);
    for (const auto& [id, spot] : physics_.inside((lo + hi) * 0.5f, (hi - lo) * 0.5f, glm::quat(1, 0, 0, 0), kNoObject))
        if (const Object& o = physics_.objects()[id]; !o.desc.dynamic || o.mass > 60) return false;
    for (float x = lo.x; x < hi.x; x += 4) for (float side : {-2.5f, 0.0f, 2.5f}) {
        const auto ground = physics_.raycast({x, 3, from.z + side}, {0, -1, 0}, 6);
        if (!ground || std::abs(ground->point.y) > 0.3f || (water && water->depth(ground->point) > 0.2f)) return false;
    }
    return true;
}

std::optional<Garage::Fetched> Garage::fetch(VehicleKind kind, glm::vec3 feet, float yaw) {
    const VehicleModel& m = vehicleModel(kind);
    auto put = [&](glm::vec3 at, float way, Where where) -> std::optional<Fetched> {
        if (!spawn(kind, at, way)) return std::nullopt;
        return Fetched{vehicles_.back().frame, where, at};
    };
    // Facing the way the player looks: straight ahead when there is room, or else beside or behind the player.
    auto ahead = [&](float side, float far) { return glm::vec3(-std::sin(yaw + side), 0, -std::cos(yaw + side)) * far; };

    if (m.fly == VehicleModel::Fly::Wings) {
        // Passenger planes start at the airport and the others at the base, unless the player stands at the other one.
        auto near = [&](const Strip& s) { return glm::distance(glm::vec2(feet.x, feet.z), glm::vec2(s.from.x + s.length * 0.5f, s.from.z)) < 230; };
        bool base = kind != VehicleKind::Airliner;
        for (const Strip& s : kStrips) if (near(s)) base = s.base;
        for (bool field : {base, !base}) for (bool sweeping : {false, true}) for (const Strip& s : kStrips) {
            if (s.base != field) continue;
            if (sweeping) sweep(s.from + glm::vec3(-14, 0.1f, -kHalf), s.from + glm::vec3(s.length, 9, kHalf));
            if (clear(s.from, s.length)) if (auto f = put(s.from, 0, field ? Where::Base : Where::Airport)) { f->where = s.base ? Where::Base : Where::Airport; return f; }
        }
        for (float up : {130.0f, 165.0f, 200.0f}) for (float x : {0.0f, -40.0f, 40.0f})      // no runway is left: it is in the air already
            if (auto f = put({std::clamp(feet.x, -250.0f, 600.0f) + x, up, std::clamp(feet.z, -450.0f, 200.0f)}, 0, Where::Air)) return f;
        return std::nullopt;
    }
    if (kind == VehicleKind::Boat) {
        auto afloat = [&](glm::vec3 at, float way, Where where) -> std::optional<Fetched> {
            const auto level = water ? water->level(at) : std::nullopt;
            if (!level) return std::nullopt;
            const auto bed = physics_.raycast({at.x, *level + 1.5f, at.z}, {0, -1, 0}, 60);
            if (bed && bed->point.y > *level - 1.0f) return std::nullopt;                     // too shallow, or something is there
            return put({at.x, *level - 0.30f, at.z}, way, where);
        };
        for (float far : {9.0f, 14.0f, 20.0f, 28.0f}) for (float side : {0.0f, 0.4f, -0.4f}) if (auto f = afloat(feet + ahead(side, far), yaw + kPi * 0.5f, Where::Here)) return f;
        for (glm::vec2 p : {glm::vec2(170, 192), {182, 205}, {170, 218}, {195, 225}, {290, 205}, {300, 225}, {250, 235}}) if (auto f = afloat({p.x, 0, p.y}, -kPi * 0.5f, Where::Harbour)) return f;
        return std::nullopt;
    }
    for (bool wider : {false, true}) for (float side : {0.0f, 0.6f, -0.6f, 1.5f, -1.5f, 3.1f}) for (float far : wider ? std::initializer_list<float>{14, 19, 25} : std::initializer_list<float>{5.5f, 7.5f, 4.2f, 10.0f}) {
        if (wider && physics_.raycast(feet + glm::vec3(0, 1.6f, 0), glm::normalize(ahead(side, 1)), far)) continue;      // not behind a wall
        const auto floor = physics_.raycast(feet + glm::vec3(0, 2.1f, 0) + ahead(side, far), {0, -1, 0}, 6);
        if (!floor || std::abs(floor->point.y - feet.y) > 1.5f) continue;
        if (auto f = put(floor->point + glm::vec3(0, 0.05f, 0), yaw + kPi * 0.5f, Where::Here)) return f;
    }
    return std::nullopt;
}

// Sets off one that was put down in the air.
void Garage::launch() {
    if (driving_ < 0) return;
    Vehicle& v = vehicles_[static_cast<size_t>(driving_)];
    v.cruise = v.model->topSpeed * 0.8f;
    v.power = v.throttle = 1;
    v.bank = 0;
    physics_.bodies().SetLinearVelocity(physics_.objects()[v.frame].body, toJolt(rotation(v, 1) * glm::vec3(v.cruise, 0, 0)));
}
} // namespace fr
