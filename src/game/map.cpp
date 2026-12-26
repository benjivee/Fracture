// The map of the whole world, on M: what stands and what has fallen, where you are, and the way to travel.
#include "game/keys.h"
#include "game/app.h"
#include "game/look.h"
#include <cstdio>
#include <string_view>

namespace fr {
namespace {
constexpr float kMaxZoom = 6;
constexpr float kDaylight = 11.0f;                            // the hour in its pictures: a high sun with clear shadows
constexpr float kHigh = 420;                                 // how high above the world they are taken

// What kind of place it is: a colour and a picture.
struct Kind { const char* name; const char* icon; ImVec4 tone; };
constexpr Kind kKinds[] = {{"City", icon::kBuilding2, {1.00f, 0.55f, 0.16f, 1}},        {"Public buildings", icon::kLandmark, {0.36f, 0.62f, 1.00f, 1}},
                           {"Industry", icon::kFactory, {0.98f, 0.78f, 0.22f, 1}}, {"Countryside", icon::kTrees, {0.42f, 0.80f, 0.36f, 1}},
                           {"Water", icon::kAnchor, {0.20f, 0.80f, 0.86f, 1}},           {"Military", icon::kShield, {0.95f, 0.36f, 0.32f, 1}},
                           {"Desert", icon::kSun, {1.00f, 0.66f, 0.40f, 1}},
                           {"Inside a building", icon::kDoorOpen, {0.80f, 0.60f, 1.00f, 1}}};
enum : int { City, Public, Work_, Country, Water_, Army, Desert, Indoors };
struct Mark { const char* place; int kind; const char* icon; bool main; };                 // main: named even when all of the world is in view
constexpr Mark kMarks[] = {
    {"City gate", City, icon::kFlag, false},          {"Downtown", City, icon::kBuilding2, false},     {"Meridian tower", City, icon::kBuilding, true},  {"Twin towers", City, icon::kBuilding2, false},
    {"Crown building", City, icon::kCrown, false},    {"Skyline tower", City, icon::kBuilding, false}, {"Harbour tower", City, icon::kBuilding, false},  {"Footbridge", City, icon::kFootprints, false},
    {"City square", City, icon::kFlag, false},        {"Clock tower", City, icon::kClock, false},      {"Park", City, icon::kTrees, true},              {"Houses", City, icon::kHouse, false},
    {"Garden flats", City, icon::kHouse, false},      {"Shopping mall", City, icon::kShoppingCart, true}, {"Stadium", City, icon::kTrophy, true},        {"Street corner", City, icon::kMapPin, false},
    {"Hospital", Public, icon::kHospital, true},      {"School", Public, icon::kSchool, true},         {"Police station", Public, icon::kShield, false}, {"Fire station", Public, icon::kFlame, false},
    {"Train station", Work_, icon::kTrainFront, true}, {"Tower crane", Work_, icon::kConstruction, false}, {"Petrol station", Work_, icon::kFuel, false}, {"Building site", Work_, icon::kHardHat, false},
    {"Test yard", Work_, icon::kBlocks, false},       {"Warehouse", Work_, icon::kWarehouse, false},   {"Workshop", Work_, icon::kWrench, false},       {"Chimney", Work_, icon::kFactory, false},
    {"Factory", Work_, icon::kFactory, true},         {"Water tower", Work_, icon::kDroplets, false},  {"Wrecking crane", Work_, icon::kConstruction, false}, {"Fuel depot", Work_, icon::kFuel, false},
    {"Container yard", Work_, icon::kContainer, false}, {"Harbor Bay", Water_, icon::kAnchor, false},  {"Freighter", Water_, icon::kShip, true},        {"Fishing pier", Water_, icon::kFish, true},
    {"Lighthouse", Water_, icon::kLightbulb, true},   {"Green Valley", Country, icon::kTrees, false},  {"Farm", Country, icon::kTractor, true},          {"Windmill", Country, icon::kWind, true},
    {"Greenhouses", Country, icon::kGrape, false},    {"Village", Country, icon::kChurch, true},       {"Forest cabin", Country, icon::kTreePine, true}, {"Military base", Army, icon::kShield, false},
    {"Base runway", Army, icon::kPlane, true},             {"Hangar 1", Army, icon::kWarehouse, false},     {"Control tower", Army, icon::kTowerControl, false}, {"Secret bunker", Army, icon::kRadiation, true},
    {"Helicopters", Army, icon::kHelicopter, false},  {"Tanks", Army, icon::kTarget, false},           {"Headquarters", Army, icon::kStar, false},
    {"Canyon town", Desert, icon::kHouse, true},      {"Canyon dam", Desert, icon::kDam, true},       {"On the dam", Desert, icon::kDam, false},        {"Canyon hotel", Desert, icon::kHotel, false},
    {"Rock arch", Desert, icon::kMountain, true},     {"Solar field", Desert, icon::kSun, false},
    {"Airport", Work_, icon::kPlaneTakeoff, true},     {"Passenger planes", Work_, icon::kPlane, false}, {"Runway", Work_, icon::kPlane, true}, {"Airport tower", Work_, icon::kTowerControl, false},
    {"East City", City, icon::kFlag, false},          {"Expanse tower", City, icon::kBuilding, true},   {"Museum", Public, icon::kLandmark, true},        {"Theater", Public, icon::kStar, false},
    {"Casino", City, icon::kCrown, true},             {"Swimming pool", Public, icon::kDroplets, true}, {"Central gardens", City, icon::kTrees, false},   {"Food hall", City, icon::kShoppingCart, false},
    {"City church", Public, icon::kChurch, false},    {"Seaside park", City, icon::kTrees, true},
    {"Dust Hills", Desert, icon::kFootprints, true},   {"Sunset Beach", Water_, icon::kSun, true},
    {"Fire Mountain", Country, icon::kMountain, true}, {"Cinder Village", City, icon::kHouse, true},     {"Crater rim", Country, icon::kFlame, true},      {"Observatory", Public, icon::kBuilding2, false}, {"Hot springs", Water_, icon::kWaves, false}};
Mark markOf(const District::Place& p) {
    if (p.indoors) return {p.name, Indoors, std::string_view(p.name) == "Tower lift" ? icon::kArrowUpDown : std::string_view(p.name) == "Hotel rooms" ? icon::kBed : icon::kDoorOpen, false};
    for (const Mark& m : kMarks) if (std::string_view(m.place) == p.name) return m;
    return {p.name, City, icon::kMapPin, false};
}
} // namespace

void App::openMap() {
    if (!started_ || board_ == Board::Result) return;
    quick_ = false;
    board_ = Board::None;
    setMenu(true);
    map_ = true;
    mapGo_ = false;
    mapZoom_ = 1;
    mapMid_ = (District::kLo + District::kHi) * 0.5f;
    mapPick_ = -1;
    mapHold_ = {-9, -9};
    mapKeyed_ = false;
    mapMouse_ = {ImGui::GetIO().MousePos.x, ImGui::GetIO().MousePos.y};      // it lies somewhere: that is not a choice yet
    mapFresh_ = 0;                                           // the world has moved on since the last time
    mapItems_.clear();
    mapShotOf_.clear();
    mapShotWanted_.clear();
}

// Arrows or W A S D go from place to place, Enter travels there, plus and minus zoom.
void App::mapKey(const std::string& k) {
    if (k == "Enter" || k == "Space") mapGo_ = true;
    if (k == "Equal" || k == "NumpadAdd") mapZoom_ = std::min(kMaxZoom, mapZoom_ * 1.4f);
    if (k == "Minus" || k == "NumpadSubtract") mapZoom_ = std::max(1.0f, mapZoom_ / 1.4f);
    const glm::vec2 way((k == "ArrowRight" || k == "KeyD") - (k == "ArrowLeft" || k == "KeyA"), (k == "ArrowDown" || k == "KeyS") - (k == "ArrowUp" || k == "KeyW"));
    if (way == glm::vec2(0) || mapPins_.empty()) return;
    const glm::vec3 feet = player_->feet(1);
    const glm::vec2 from = mapPick_ >= 0 ? mapPins_[static_cast<size_t>(mapPick_)] : (glm::vec2(feet.x, feet.z) - glm::vec2(mapView_)) * mapView_.z;
    float best = 1e9f;
    int to = mapPick_;
    for (int i = 0; i < static_cast<int>(mapPins_.size()); ++i) {
        const glm::vec2 d = mapPins_[static_cast<size_t>(i)] - from;
        const float ahead = glm::dot(d, way), aside = std::abs(glm::dot(d, glm::vec2(way.y, way.x)));
        if (i == mapPick_ || ahead < 1 || aside > ahead * 2) continue;
        if (const float far = ahead + aside * 2; far < best) { best = far; to = i; }
    }
    mapPick_ = to;
    mapKeyed_ = true;
}

void App::travel(const District::Place& p) {
    if (work_.active()) return;
    grabber_->release();
    if (garage_->driven()) getOut();
    const auto to = district_->arrive(p);
    if (!to) { say("There is no room to stand there"); return; }
    const bool beside = glm::distance(to->at, p.at) > 0.5f;
    player_->teleport(to->at, to->yaw, to->pitch);
    fromHome_ = false;
    setMenu(false);
    if (beside && *p.name) say(std::string(p.name) + (p.indoors ? " is gone or blocked. This is the ground beside it" : " is blocked. This is beside it"));
    else if (*p.name) say(p.name);
}

// Its pictures are the world itself, drawn from above. Nothing moves while the map is open, so once is enough: one piece in each frame.
void App::mapPictures() {
    const FrameView::Sky clear;
    renderer_->apply(user_.gfx);
    const glm::vec2 world = District::kHi - District::kLo, piece = world / glm::vec2(kPieces);
    if (mapFresh_ < static_cast<int>(mapPieces_.size())) {
        const glm::quat down = glm::angleAxis(-1.5707963f, glm::vec3(1, 0, 0));
        if (mapItems_.empty()) {
            const glm::vec2 mid = (District::kLo + District::kHi) * 0.5f;
            const Camera eye{{mid.x, kHigh, mid.y}, {0, -1, 0}, down, 1.0f};
            collect(mapItems_, 1, &eye, true);
        }
        const glm::vec2 at = District::kLo + piece * (glm::vec2(mapFresh_ % kPieces.x, mapFresh_ / kPieces.x) + 0.5f);
        FrameView v;
        v.camPos = {at.x, kHigh, at.y};
        v.camRot = down;
        v.over = piece.y * 0.5f;
        v.sunDir = sunAt(kDaylight);
        v.sky = clear;
        renderer_->picture(mapPieces_[static_cast<size_t>(mapFresh_)], v, mapItems_, 640, static_cast<int>(640 * piece.y / piece.x + 0.5f));
        if (++mapFresh_ == static_cast<int>(mapPieces_.size())) { mapItems_.clear(); mapItems_.shrink_to_fit(); }
    }
    if (mapShotWanted_ != mapShotOf_ && !mapShotWanted_.empty()) {
        mapShotOf_ = mapShotWanted_;
        items_.clear();
        collect(items_, 1, &mapShotFrom_);
        FrameView v;
        v.camPos = mapShotFrom_.pos;
        v.camRot = mapShotFrom_.rot;
        v.fovY = mapShotFrom_.fovY;
        v.sunDir = sunAt(kDaylight);
        v.sky = clear;
        renderer_->picture(mapShot_, v, items_, 560, 315);
    }
}

void App::drawWorldMap() {
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::SetNextWindowPos({0, 0});
    ImGui::SetNextWindowSize(sz);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0);
    ImGui::Begin("map", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar(3);
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddRectFilled({0, 0}, sz, IM_COL32(9, 12, 15, 255));

    // Where the world goes: right of the column with the words, or under them in a narrow window.
    const bool narrow = sz.x < 760;
    const glm::vec2 a(narrow ? 0 : 312, narrow ? 112 : 0), room(sz.x - a.x, sz.y - a.y), world = District::kHi - District::kLo;
    const float fit = std::min((room.x - 24) / world.x, (room.y - 24) / world.y);
    const ImVec2 mouse = ImGui::GetIO().MousePos;
    ImGui::SetCursorPos({a.x, a.y});
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("world", {std::max(room.x, 1.0f), std::max(room.y, 1.0f)});
    const bool over = ImGui::IsItemHovered(), dragging = ImGui::IsItemActive();
    const bool click = ImGui::IsItemDeactivated() && over && ImGui::GetIO().MouseDragMaxDistanceSqr[0] < 36;
    if (const float wheel = ImGui::GetIO().MouseWheel; over && wheel != 0) {                    // the spot under the pointer stays where it is
        const glm::vec2 cursor(mouse.x, mouse.y), off = cursor - a - room * 0.5f;
        if (glm::distance(cursor, mapHold_) > 3) { mapHold_ = cursor; mapHeld_ = mapMid_ + off / (fit * mapZoom_); }
        mapZoom_ = std::clamp(mapZoom_ * std::exp(std::clamp(wheel, -3.0f, 3.0f) * 0.15f), 1.0f, kMaxZoom);
        mapMid_ = mapHeld_ - off / (fit * mapZoom_);
    }
    const float scale = fit * mapZoom_;
    if (dragging) { mapKeyed_ = false; mapHold_ = {-9, -9}; }
    if (dragging && ImGui::GetIO().MouseDragMaxDistanceSqr[0] >= 36) mapMid_ -= glm::vec2(ImGui::GetIO().MouseDelta.x, ImGui::GetIO().MouseDelta.y) / scale;

    // Pins: on the building of the same name, or on the spot itself. Those that would cover each other move apart.
    const auto& places = district_->places();
    const auto& sites = destruction_->sites();
    std::vector<glm::vec2> pins;
    for (const auto& p : places) {
        glm::vec2 at(p.at.x, p.at.z);
        for (const auto& s : sites) if (s.planned && !s.small && s.name == p.name) { at = (s.lo + s.hi) * 0.5f; break; }
        pins.push_back(at);
    }
    const glm::vec2 half = room * 0.5f / scale, margin(8);
    if (mapPick_ >= static_cast<int>(pins.size())) mapPick_ = -1;
    if (mapPick_ >= 0 && mapKeyed_) {                        // chosen with the keys, perhaps out of sight
        const glm::vec2 p = pins[static_cast<size_t>(mapPick_)], keep = glm::max(half - 40.0f / scale, glm::vec2(0));
        mapMid_ = glm::clamp(mapMid_, p - keep, p + keep);
    }
    for (int k = 0; k < 2; ++k) {
        const float lo = District::kLo[k] - margin[k] + half[k], hi = District::kHi[k] + margin[k] - half[k];
        mapMid_[k] = lo < hi ? std::clamp(mapMid_[k], lo, hi) : (lo + hi) * 0.5f;
    }
    const glm::vec2 corner = mapMid_ - (a + room * 0.5f) / scale;                              // the world at the left top of the screen
    mapView_ = {corner, scale, 0};
    auto at = [&](glm::vec2 p) { const glm::vec2 s = (p - corner) * scale; return ImVec2(s.x, s.y); };
    for (auto& p : pins) p = (p - corner) * scale;
    constexpr float kApart = 21;
    for (int round = 0; round < 30; ++round) for (size_t i = 0; i < pins.size(); ++i) for (size_t j = i + 1; j < pins.size(); ++j) {
        glm::vec2 gap = pins[j] - pins[i];
        const float far = glm::length(gap);
        if (far >= kApart) continue;
        gap = far > 0.1f ? gap / far : glm::vec2(std::cos(static_cast<float>(j)), std::sin(static_cast<float>(j)));
        pins[i] -= gap * (kApart - far) * 0.5f;
        pins[j] += gap * (kApart - far) * 0.5f;
    }
    mapPins_ = pins;

    d->PushClipRect({a.x, a.y}, sz, true);
    const glm::vec2 piece = world / glm::vec2(kPieces);
    for (int i = 0; i < static_cast<int>(mapPieces_.size()); ++i) if (const Picture& p = mapPieces_[static_cast<size_t>(i)]; p.tex) {
        const glm::vec2 lo = District::kLo + piece * glm::vec2(i % kPieces.x, i / kPieces.x);
        d->AddImage(static_cast<ImTextureID>(p.tex), at(lo), at(lo + piece), {0, 1}, {1, 0});
    }
    if (mapFresh_ < static_cast<int>(mapPieces_.size())) {   // a plain map until the picture is there
        for (int i = mapFresh_; i < static_cast<int>(mapPieces_.size()); ++i) if (!mapPieces_[static_cast<size_t>(i)].tex) {
            const glm::vec2 lo = District::kLo + piece * glm::vec2(i % kPieces.x, i / kPieces.x);
            d->AddRectFilled(at(lo), at(lo + piece), IM_COL32(24, 32, 36, 255));
        }
    }
    const glm::vec2 point = glm::vec2(mouse.x, mouse.y) / scale + corner;
    int under = -1;                                          // the building under the pointer
    for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
        const auto& s = sites[i];
        if (!s.planned || s.small || i >= outlines_.size()) continue;
        const float left = static_cast<float>(whole_[i]) / static_cast<float>(s.planned);
        if (left <= 0.985f) {                                // the picture shows the ruin, the colour makes it easy to find
            const ImU32 line = left > 0.5f ? IM_COL32(255, 178, 64, 255) : IM_COL32(255, 78, 52, 255);
            drawOutline(d, outlines_[i], corner, scale, left > 0.5f ? IM_COL32(255, 160, 40, 46) : IM_COL32(230, 50, 30, 66), line, 1.6f);
        }
        if (over && !mapKeyed_ && point.x > s.lo.x && point.x < s.hi.x && point.y > s.lo.y && point.y < s.hi.y && outlines_[i].has(point)) under = static_cast<int>(i);
        if (work_.active() && work_.target(i)) drawOutline(d, outlines_[i], corner, scale, 0, IM_COL32(90, 190, 255, 255), 3.0f);
    }
    if (under >= 0) {
        drawOutline(d, outlines_[static_cast<size_t>(under)], corner, scale, IM_COL32(255, 255, 255, 40), col(kInk), 2.0f);
    }

    // The pointer chooses when it moves, and the keys when they are pressed.
    const glm::vec2 now(mouse.x, mouse.y);
    if (over && !dragging && (now != mapMouse_ || click)) {
        mapPick_ = -1;
        mapKeyed_ = false;
        float best = 13;
        for (size_t i = 0; i < pins.size(); ++i) if (const float far = glm::distance(pins[i], now); far < best) { best = far; mapPick_ = static_cast<int>(i); }
        if (mapPick_ < 0 && under >= 0)
            for (size_t i = 0; i < places.size(); ++i) if (sites[static_cast<size_t>(under)].name == places[i].name) mapPick_ = static_cast<int>(i);
    }
    mapMouse_ = now;

    // Names, as many as fit: the regions first, then the chosen place, then the rest.
    std::vector<glm::vec4> taken;
    auto write = [&](glm::vec2 mid, float size, ImU32 c, const std::string& text, bool always) {
        const ImVec2 t = font_->CalcTextSizeA(size, 9999, 0, text.c_str());
        const glm::vec4 box(mid.x - t.x * 0.5f - 4, mid.y - 1, mid.x + t.x * 0.5f + 4, mid.y + t.y + 1);
        if (!always && std::any_of(taken.begin(), taken.end(), [&](const glm::vec4& b) { return box.x < b.z && box.z > b.x && box.y < b.w && box.w > b.y; })) return false;
        if (always) { d->AddRectFilled({box.x - 5, box.y - 3}, {box.z + 5, box.w + 3}, col(kPanel), 6); d->AddRect({box.x - 5, box.y - 3}, {box.z + 5, box.w + 3}, col(kInk, 0.16f), 6); }
        else for (glm::vec2 o : {glm::vec2(-1, 0), {1, 0}, {0, -1}, {0, 1}, {1, 1}}) d->AddText(font_, size, {mid.x - t.x * 0.5f + o.x, mid.y + o.y}, IM_COL32(6, 10, 14, 170), text.c_str());     // readable on any ground
        d->AddText(font_, size, {mid.x - t.x * 0.5f, mid.y}, c, text.c_str());
        taken.push_back(box);
        return true;
    };
    for (const auto& p : pins) taken.push_back({p.x - 10, p.y - 10, p.x + 10, p.y + 10});
    if (mapPick_ >= 0) {
        const ImVec2 t = font_->CalcTextSizeA(16, 9999, 0, places[static_cast<size_t>(mapPick_)].name);
        const glm::vec2 p = pins[static_cast<size_t>(mapPick_)];
        taken.push_back({p.x - t.x * 0.5f - 10, p.y + 12, p.x + t.x * 0.5f + 10, p.y + 44});
    }
    for (const auto& r : District::areas()) {
        glm::vec2 spot((r.lo.x + r.hi.x) * 0.5f, r.lo.y);
        float dy = r.lo.y == District::kLo.y ? 10.0f : -26.0f, size = 19;
        const std::string_view name(r.name);
        if (name == "Harbor Bay") { spot = {219, 215}; dy = 0; }
        if (name == "Metro City") { spot = {410, -80}; dy = -24; }
        if (name == "Industrial District") size = 14;
        std::string big;
        for (const char c : name) { big += static_cast<char>(std::toupper(static_cast<unsigned char>(c))); }
        const ImVec2 p = at(spot);
        write({p.x, p.y + dy}, size, IM_COL32(255, 255, 255, 235), big, false);
    }
    auto pin = [&](size_t i, float r) {
        const Mark m = markOf(places[i]);
        const ImVec2 p(pins[i].x, pins[i].y);
        d->AddCircleFilled({p.x, p.y + 1.5f}, r + 1.8f, IM_COL32(0, 0, 0, 110));
        d->AddCircleFilled(p, r + 1.2f, IM_COL32(12, 16, 20, 255));
        d->AddCircleFilled(p, r, col(kKinds[m.kind].tone));
        picto(d, m.icon, p, r * 1.35f, IM_COL32(10, 13, 17, 255));
    };
    for (int round = 0; round < 2; ++round) for (size_t i = 0; i < places.size(); ++i) {
        const Mark m = markOf(places[i]);
        if (m.main != (round == 0)) continue;
        if (static_cast<int>(i) == mapPick_ || (!m.main && mapZoom_ < 1.6f)) continue;
        const float w = font_->CalcTextSizeA(13, 9999, 0, places[i].name).x * 0.5f + 16;
        for (glm::vec2 off : {glm::vec2(0, 11), {0, -28}, {w, -8}, {-w, -8}}) if (write(pins[i] + off, 13.5f, col(kInk), places[i].name, false)) break;
    }
    if (mapZoom_ > 1.7f) for (const auto& s : sites) {       // the other buildings, once there is room for their names
        if (!s.planned || s.small || std::any_of(places.begin(), places.end(), [&](const auto& p) { return s.name == p.name; })) continue;
        const ImVec2 p = at((s.lo + s.hi) * 0.5f);
        write({p.x, p.y - 8}, 13, col(kInk, 0.85f), s.name, false);
    }
    for (size_t i = 0; i < places.size(); ++i) if (static_cast<int>(i) != mapPick_) pin(i, 9);
    const glm::vec3 feet = player_->feet(1), v = glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0)) * glm::vec3(0, 0, -1);
    const ImVec2 me = at({feet.x, feet.z});
    const float beat = std::fmod(static_cast<float>(ImGui::GetTime()), 1.6f) / 1.6f;             // a ring that opens around the player, so that the eye finds it
    d->AddCircle(me, 12 + 26 * beat, IM_COL32(120, 255, 140, static_cast<int>(220 * (1 - beat))), 0, 2.5f);
    auto arrow = [&](float s, ImU32 c) { d->AddTriangleFilled({me.x + v.x * 13 * s, me.y + v.z * 13 * s}, {me.x - (v.x * 8 + v.z * 9) * s, me.y - (v.z * 8 - v.x * 9) * s}, {me.x - (v.x * 8 - v.z * 9) * s, me.y - (v.z * 8 + v.x * 9) * s}, c); };
    arrow(1.45f, IM_COL32(9, 12, 15, 255));
    arrow(1.0f, IM_COL32(120, 255, 140, 255));
    if (mapPick_ >= 0) {
        const glm::vec2 p = pins[static_cast<size_t>(mapPick_)];
        d->AddCircle({p.x, p.y}, 17, col(kInk), 0, 2.5f);
        pin(static_cast<size_t>(mapPick_), 13);
        write({p.x, p.y + 21}, 16, col(kInk), places[static_cast<size_t>(mapPick_)].name, true);
    } else if (under >= 0) {
        write({now.x, now.y + 22}, 16, col(kInk), sites[static_cast<size_t>(under)].name, true);
    }
    d->PopClipRect();

    // The place that is pointed at, or the one the player stands in.
    const District::Place* chosen = mapPick_ >= 0 ? &places[static_cast<size_t>(mapPick_)] : nullptr;
    int shown = under;
    if (chosen) { shown = -1; for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) if (sites[i].planned && !sites[i].small && sites[i].name == chosen->name) shown = static_cast<int>(i); }
    if (chosen) {
        mapShotWanted_ = chosen->name;
        const glm::quat q = glm::angleAxis(chosen->yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(chosen->pitch, glm::vec3(1, 0, 0));
        mapShotFrom_ = {chosen->at + glm::vec3(0, 1.7f, 0), q * glm::vec3(0, 0, -1), q, 1.05f};
    } else if (shown >= 0) {                                 // no spot of its own: seen from the air, from the south
        const auto& s = sites[static_cast<size_t>(shown)];
        mapShotWanted_ = s.name;
        const float across = glm::length(s.hi - s.lo), away = 12 + across * 1.05f;
        const glm::quat q = glm::angleAxis(0.6f, glm::vec3(0, 1, 0)) * glm::angleAxis(-0.42f, glm::vec3(1, 0, 0));
        const glm::vec2 mid = (s.lo + s.hi) * 0.5f;
        mapShotFrom_ = {glm::vec3(mid.x, 4, mid.y) - q * glm::vec3(0, 0, -1) * away, q * glm::vec3(0, 0, -1), q, 0.95f};
    } else {                                                 // what the player sees
        mapShotWanted_ = "You";
        const glm::quat q = glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0));
        mapShotFrom_ = {feet + glm::vec3(0, 1.7f, 0), q * glm::vec3(0, 0, -1), q, 1.05f};
    }

    // The column with the words.
    d->AddRectFilled({0, 0}, narrow ? ImVec2(sz.x, a.y) : ImVec2(a.x, sz.y), col(kRail));
    if (!narrow) d->AddLine({a.x, 0}, {a.x, sz.y}, col(kInk, 0.10f));
    const float w = narrow ? sz.x - 32 : a.x - 40;
    ImGui::SetCursorPos({20, 16});
    ImGui::BeginChild("words", {w + 4, narrow ? a.y - 16 : sz.y - 24}, 0, ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground | (narrow ? ImGuiWindowFlags_NoScrollbar : 0));
    headline("Map", 28);
    ImGui::SameLine(w - 40);
    const bool shut = button(icon::kX, "##Close", {40, 36});
    ImGui::PushTextWrapPos(w);
    ImGui::PushFont(nullptr, 15);
    if (work_.active()) ImGui::TextColored(kAccent, "In a challenge you get about on foot. Travelling by map belongs to free play.");
    else ImGui::TextColored(kQuiet, "Click anywhere to go there. The game is paused.");
    ImGui::PopFont();
    if (!narrow) {
        ImGui::Dummy({0, 4});
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImDrawList* l = ImGui::GetWindowDrawList();
        const float tall = w * 9 / 16;
        const ImVec2 q(p.x + w, p.y + tall);
        const bool pointed = chosen || shown >= 0;
        l->AddRectFilled(p, {q.x, q.y + 74}, col(kField), 10);
        if (mapShot_.tex && mapShotOf_ == mapShotWanted_) l->AddImageRounded(static_cast<ImTextureID>(mapShot_.tex), p, q, {0, 1}, {1, 0}, IM_COL32_WHITE, 10, ImDrawFlags_RoundCornersTop);
        else picto(l, icon::kCamera, {(p.x + q.x) * 0.5f, (p.y + q.y) * 0.5f}, 40, col(kInk, 0.16f));
        const Mark m = chosen ? markOf(*chosen) : Mark{"", City, icon::kBuilding2, false};
        const glm::vec3 spot = chosen ? chosen->at : shown >= 0 ? sites[static_cast<size_t>(shown)].centre : feet;
        const char* name = chosen ? chosen->name : shown >= 0 ? sites[static_cast<size_t>(shown)].name.c_str() : District::regionAt(feet);
        l->AddCircleFilled({p.x + 26, q.y + 26}, 14, pointed ? col(kKinds[m.kind].tone) : IM_COL32(120, 255, 140, 255));
        picto(l, pointed ? m.icon : icon::kNavigation, {p.x + 26, q.y + 26}, 18, IM_COL32(10, 13, 17, 255));
        l->AddText(font_, 19, {p.x + 50, q.y + 8}, col(kInk), name);
        char below[96];
        if (!pointed) std::snprintf(below, sizeof below, "You are here");
        else std::snprintf(below, sizeof below, "%s%s", District::regionAt(spot), chosen && chosen->indoors ? ", indoors" : "");
        l->AddText(font_, 14, {p.x + 50, q.y + 30}, col(kQuiet), below);
        if (shown >= 0) {                                    // how much of it still stands
            const float left = static_cast<float>(whole_[static_cast<size_t>(shown)]) / static_cast<float>(sites[static_cast<size_t>(shown)].planned), bx = p.x + 14, bw = w - 28, by = q.y + 58;
            l->AddRectFilled({bx, by}, {bx + bw, by + 6}, col(kInk, 0.12f), 3);
            if (left > 0.02f) l->AddRectFilled({bx, by}, {bx + bw * left, by + 6}, left > 0.985f ? IM_COL32(110, 210, 120, 255) : left > 0.5f ? IM_COL32(255, 176, 60, 255) : IM_COL32(230, 66, 44, 255), 3);
        }
        ImGui::Dummy({w, tall + 74});
        ImGui::Dummy({0, 6});
        ImGui::PushFont(nullptr, 15);
        const float left = ImGui::GetCursorPosX(), top = ImGui::GetCursorPosY();
        for (int i = 0; i < static_cast<int>(std::size(kKinds)); ++i) {
            const ImVec2 c = ImGui::GetWindowPos();
            const float x = left + static_cast<float>(i % 2) * 118, y = top + static_cast<float>(i / 2) * 27;
            l->AddCircleFilled({c.x + x + 10, c.y + y + 10 - ImGui::GetScrollY()}, 9, col(kKinds[i].tone));
            picto(l, kKinds[i].icon, {c.x + x + 10, c.y + y + 10 - ImGui::GetScrollY()}, 12, IM_COL32(10, 13, 17, 255));
            ImGui::SetCursorPos({x + 26, y});
            ImGui::TextColored(kInk, "%s", kKinds[i].name);
        }
        ImGui::SetCursorPos({left, top + 5 * 27 + 6});
        auto swatch = [&](ImU32 c, const char* text) {
            const ImVec2 at0 = ImGui::GetCursorScreenPos();
            l->AddRect({at0.x + 2, at0.y + 3}, {at0.x + 18, at0.y + 16}, c, 3, 2.0f);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 26);
            ImGui::TextColored(kInk, "%s", text);
        };
        swatch(IM_COL32(255, 178, 64, 255), "Damaged building");
        swatch(IM_COL32(255, 78, 52, 255), "Mostly gone");
        ImGui::Dummy({0, 6});
        ImGui::TextColored(kQuiet, "%s", keys::word("Scroll to zoom, drag to move. By keyboard:\narrows choose, Enter goes, {M} closes.").c_str());
        ImGui::PopFont();
    }
    ImGui::PopTextWrapPos();
    ImGui::EndChild();

    // Zoom, in the corner of the picture where the hand is.
    ImGui::SetCursorPos({sz.x - 60, sz.y - 164});
    ImGui::BeginChild("zoom", {48, 156}, 0, ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground | ImGuiWindowFlags_NoScrollbar);
    for (int i = 0; i < 3; ++i) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        ImGui::GetWindowDrawList()->AddRectFilled(p, {p.x + 44, p.y + 42}, col(kPanel), 8);
        if (button(i == 0 ? icon::kPlus : i == 1 ? icon::kMinus : icon::kMaximize, i == 0 ? "##Zoom in" : i == 1 ? "##Zoom out" : "##Whole world", {44, 42})) mapZoom_ = i == 0 ? std::min(kMaxZoom, mapZoom_ * 1.4f) : i == 1 ? std::max(1.0f, mapZoom_ / 1.4f) : 1.0f;
    }
    ImGui::EndChild();

    const bool go = std::exchange(mapGo_, false);
    if (shut) setMenu(false);
    else if (!work_.active() && (go || click)) {
        if (mapPick_ >= 0) travel(District::Place(places[static_cast<size_t>(mapPick_)]));
        else if (click) {
            if (auto to = district_->landing(under >= 0 ? (sites[static_cast<size_t>(under)].lo + sites[static_cast<size_t>(under)].hi) * 0.5f : point, player_->yaw())) {
                const std::string name = under >= 0 ? sites[static_cast<size_t>(under)].name : "";
                travel(*to);
                if (!name.empty()) say(name);
            } else say("There is no room to stand there");
        }
    }
    ImGui::End();
}

std::string App::mapState() const {
    std::string s = ",\"map\":" + std::to_string(map_) + ",\"mapFresh\":" + std::to_string(mapFresh_) + ",\"mapShot\":\"" + mapShotOf_ + "\",\"mapZoom\":" + std::to_string(mapZoom_) + ",\"mapView\":[" + std::to_string(mapView_.x) + "," + std::to_string(mapView_.y) + "," + std::to_string(mapView_.z)
                  + "],\"mapPick\":\"" + (mapPick_ >= 0 && mapPick_ < static_cast<int>(district_->places().size()) ? district_->places()[static_cast<size_t>(mapPick_)].name : "") + "\",\"mapPins\":{";
    if (map_) for (size_t i = 0; i < mapPins_.size(); ++i) s += std::string(i ? "," : "") + "\"" + district_->places()[i].name + "\":[" + std::to_string(static_cast<int>(mapPins_[i].x)) + "," + std::to_string(static_cast<int>(mapPins_[i].y)) + "]";
    return s + "}";
}
} // namespace fr
