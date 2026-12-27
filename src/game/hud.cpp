#include "game/keys.h"
#include "font_ttf.h"
#include "icons_ttf.h"
#include "game/app.h"
#include "game/look.h"
#include "platform/web.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <imgui.h>

namespace fr {
namespace {
std::string mass(float kg) {
    char b[48];
    if (kg >= 1000) std::snprintf(b, sizeof b, "%.2f t", kg / 1000);
    else if (kg >= 10) std::snprintf(b, sizeof b, "%.0f kg", kg);
    else std::snprintf(b, sizeof b, "%.1f kg", kg);
    return b;
}
// A slider that shows how far it is, not only where its handle stands.
bool bar(const char* id, float* v, float lo, float hi, const char* fmt, ImGuiSliderFlags f = 0) {
    const ImVec2 a = ImGui::GetCursorScreenPos();
    const float w = ImGui::CalcItemWidth(), h = ImGui::GetFrameHeight();
    const float at = f & ImGuiSliderFlags_Logarithmic ? std::log(*v / lo) / std::log(hi / lo) : (*v - lo) / (hi - lo);
    ImGui::GetWindowDrawList()->AddRectFilled(a, {a.x + 10 + (w - 20) * std::clamp(at, 0.0f, 1.0f), a.y + h}, col(kAccent, 0.30f), 8, ImDrawFlags_RoundCornersLeft);
    return ImGui::SliderFloat(id, v, lo, hi, fmt, f | ImGuiSliderFlags_AlwaysClamp);
}
void slider(const char* label, float* v, float lo, float hi, const char* fmt, float standard, ImGuiSliderFlags f = 0) {
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    const float button = ImGui::CalcTextSize("Default").x + 2 * ImGui::GetStyle().FramePadding.x;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - kGutter - button);
    ImGui::BeginDisabled(*v == standard);
    if (ImGui::SmallButton("Default")) *v = standard;
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-kGutter);
    bar("##v", v, lo, hi, fmt, f);
    ImGui::PopID();
}
const char* pictureOf(Tool t) {
    static constexpr const char* list[] = {icon::kHand, icon::kMagnet, icon::kHammer, icon::kBomb, icon::kScissors, icon::kWrench, icon::kScanEye, icon::kToyBrick,
                                           icon::kFishingHook, icon::kZap, icon::kDrill, icon::kLaser, icon::kSparkles, icon::kCrosshair, icon::kDisc3, icon::kCircle, icon::kGrape,
                                           icon::kRocket, icon::kTimer, icon::kFuel, icon::kPlane, icon::kFlame, icon::kFireExtinguisher, icon::kCylinder};
    static_assert(std::size(list) == kToolCount);
    return list[static_cast<int>(t)];
}
const char* pictureOf(VehicleKind k) {
    switch (k) {
    case VehicleKind::Bulldozer: return icon::kTractor;
    case VehicleKind::RocketTruck: return icon::kRocket;
    case VehicleKind::Crane: return icon::kConstruction;
    case VehicleKind::Tank: return icon::kTarget;
    case VehicleKind::Helicopter: return icon::kHelicopter;
    case VehicleKind::RamTruck: return icon::kTruck;
    case VehicleKind::Racer: return icon::kGauge;
    case VehicleKind::Bomber: return icon::kBomb;
    case VehicleKind::Jet: return icon::kNavigation;
    case VehicleKind::Stealth: return icon::kRadiation;
    case VehicleKind::Airliner: return icon::kPlane;
    case VehicleKind::PoliceCar: return icon::kShield;
    case VehicleKind::Ambulance: return icon::kHospital;
    case VehicleKind::FireTruck: return icon::kFlame;
    case VehicleKind::Bus: return icon::kBus;
    case VehicleKind::Boat: return icon::kSailboat;
    default: return icon::kCar;
    }
}
constexpr const char* kDisasterPictures[] = {icon::kTornado, icon::kActivity, icon::kFlame, icon::kSparkles, icon::kDam, icon::kWaves, icon::kMountain};
constexpr const char* kDisasterWords[] = {"Goes from building to building for a minute", "Shakes everything around you", "One big one, where you look", "Twelve small ones around that spot", "The lake of Red Canyon floods the town", "Out of the sea, over Harbor Bay and East City", "Fire Mountain pours lava over Cinder Village"};
constexpr const char* kWeatherPictures[] = {icon::kSun, icon::kCloud, icon::kCloudRain, icon::kCloudLightning, icon::kCloudFog, icon::kSnowflake};
} // namespace

void App::styleUi() {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig fc;
    fc.FontDataOwnedByAtlas = false;
    font_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(font_ttf), sizeof font_ttf, 17.0f, &fc);
    fc.MergeMode = true;                                      // the pictures are letters of the same font
    fc.GlyphOffset = {0, 0};
    io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(icons_ttf), sizeof icons_ttf, 17.0f, &fc);
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = {20, 18};
    s.FramePadding = {12, 8};
    s.ItemSpacing = {8, 9};
    s.WindowRounding = 14;
    s.ChildRounding = 10;
    s.FrameRounding = 8;
    s.GrabRounding = 6;
    s.ScrollbarRounding = 5;
    s.GrabMinSize = 16;
    s.WindowBorderSize = s.FrameBorderSize = 1;
    s.ScrollbarSize = 10;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kInk;
    c[ImGuiCol_TextDisabled] = kQuiet;
    c[ImGuiCol_WindowBg] = kPanel;
    c[ImGuiCol_Border] = c[ImGuiCol_Separator] = kLine;
    c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = kField;
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = kFieldHot;
    c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = {1, 1, 1, 0.18f};
    c[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
    c[ImGuiCol_ScrollbarGrab] = {1, 1, 1, 0.14f};
    c[ImGuiCol_ScrollbarGrabHovered] = c[ImGuiCol_ScrollbarGrabActive] = {1, 1, 1, 0.28f};
    c[ImGuiCol_NavCursor] = kInk;
    c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = c[ImGuiCol_CheckMark] = kAccent;
}

void drawOutline(ImDrawList* d, const Outline& o, glm::vec2 corner, float scale, ImU32 fill, ImU32 line, float wide) {
    auto at = [&](glm::vec2 p) { return ImVec2((p.x - corner.x) * scale, (p.y - corner.y) * scale); };
    if (fill >> IM_COL32_A_SHIFT) {
        const ImDrawListFlags was = d->Flags;
        d->Flags &= ~ImDrawListFlags_AntiAliasedFill;        // soft edges would show as seams between the strips
        for (const auto& b : o.bands) d->AddQuadFilled(at(b[0]), at(b[1]), at(b[2]), at(b[3]), fill);
        d->Flags = was;
    }
    for (const auto& l : o.loops) {
        for (glm::vec2 p : l) d->PathLineTo(at(p));
        d->PathStroke(line, ImDrawFlags_Closed, wide);
    }
}

// What lies around the player, seen from above, and the state of the building the player is at.
void App::drawMap() {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const glm::vec3 here = player_->feet(alpha_);
    constexpr glm::vec2 view(70, 56);                        // metres to each side
    const glm::vec2 mid = glm::clamp(glm::vec2(here.x, here.z), District::kLo + view, District::kHi - view), lo = mid - view, hi = mid + view;
    const float scale = 1.3f, wide = (hi.x - lo.x) * scale, tall = (hi.y - lo.y) * scale;
    const ImVec2 a(24, 20);
    auto at = [&](glm::vec2 p) { return ImVec2(a.x + (std::clamp(p.x, lo.x, hi.x) - lo.x) * scale, a.y + (std::clamp(p.y, lo.y, hi.y) - lo.y) * scale); };
    d->AddRectFilled({a.x - 6, a.y - 6}, {a.x + wide + 6, a.y + tall + 6}, col(kPanel, 0.72f), 8);
    for (const auto& r : district_->pools()) if (r.lo.x < hi.x && r.hi.x > lo.x && r.lo.y < hi.y && r.hi.y > lo.y) d->AddRectFilled(at(r.lo), at(r.hi), IM_COL32(40, 130, 150, 150));
    for (const auto& r : district_->roads()) if (r.lo.x < hi.x && r.hi.x > lo.x && r.lo.y < hi.y && r.hi.y > lo.y) d->AddRectFilled(at(r.lo), at(r.hi), IM_COL32(255, 255, 255, 34));
    const auto& sites = destruction_->sites();
    const glm::vec2 corner = lo - glm::vec2(a.x, a.y) / scale;                                  // the world at the left top of the screen
    d->PushClipRect(a, {a.x + wide, a.y + tall}, true);
    for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
        if (!sites[i].planned || sites[i].small || sites[i].lo.x > hi.x || sites[i].hi.x < lo.x || sites[i].lo.y > hi.y || sites[i].hi.y < lo.y) continue;
        const float left = static_cast<float>(whole_[i]) / static_cast<float>(sites[i].planned);
        const ImU32 c = left > 0.985f ? IM_COL32(214, 222, 229, 255) : left > 0.5f ? IM_COL32(255, 176, 60, 255) : IM_COL32(225, 62, 36, 255);
        const ImU32 foot = left > 0.985f ? IM_COL32(136, 146, 156, 255) : left > 0.5f ? IM_COL32(176, 118, 40, 255) : IM_COL32(150, 42, 26, 255);     // what a slimmer tower stands on
        if (i >= outlines_.size()) continue;
        const Outline& o = outlines_[i];
        const bool target = work_.active() && work_.target(i), marked = target || static_cast<int>(i) == near_;
        if (marked) drawOutline(d, o, corner, scale, 0, target ? IM_COL32(90, 190, 255, 255) : col(kAccent), target ? 6.0f : 4.0f);
        drawOutline(d, o, corner, scale, o.tower ? foot : c, o.tower ? foot : c, 1.0f);
        if (o.tower) drawOutline(d, *o.tower, corner, scale, c, c, 1.0f);
    }
    d->PopClipRect();
    const glm::vec3 v = glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0)) * glm::vec3(0, 0, -1);
    const ImVec2 me = at({here.x, here.z});
    d->AddTriangleFilled({me.x + v.x * 8, me.y + v.z * 8}, {me.x - v.x * 4 - v.z * 5, me.y - v.z * 4 + v.x * 5}, {me.x - v.x * 4 + v.z * 5, me.y - v.z * 4 - v.x * 5}, col(kAccent));
    if (near_ < 0 || static_cast<size_t>(near_) >= whole_.size()) return;
    const auto& s = sites[static_cast<size_t>(near_)];
    char b[120];
    std::snprintf(b, sizeof b, "%d of %d parts whole   |   load %d%%", whole_[static_cast<size_t>(near_)], s.planned, std::min(999, static_cast<int>(s.worst * 100)));
    const float y = a.y + tall + 14;
    d->AddRectFilled({a.x - 6, y}, {a.x + std::max(wide, font_->CalcTextSizeA(14, 9999, 0, b).x + 16) + 6, y + 50}, col(kPanel, 0.72f), 8);
    d->AddText(font_, 17, {a.x + 6, y + 6}, col(kInk), s.name.c_str());
    d->AddText(font_, 14, {a.x + 6, y + 27}, s.worst > 0.9f ? col(kAccent) : col(kQuiet), b);
}

// Two rows: the sets on the number keys, and above them the tools of the set in hand.
void App::drawTools() {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    auto row = [&](float y, const std::vector<std::string>& names, int on, auto free) {
        float total = 0;
        for (auto& n : names) total += font_->CalcTextSizeA(14, 9999, 0, n.c_str()).x + 20;
        const float x0 = std::max(306.0f, (sz.x - total) * 0.5f);
        if (x0 + total > sz.x - 24) return;                  // a narrow window shows only the tool in hand
        float x = x0;
        d->AddRectFilled({x0 - 4, y}, {x0 + total + 4, y + 32}, col(kPanel, 0.80f), 8);
        for (int i = 0; i < static_cast<int>(names.size()); ++i) {
            const std::string& text = names[static_cast<size_t>(i)];
            const float w = font_->CalcTextSizeA(14, 9999, 0, text.c_str()).x + 20;
            if (on == i) d->AddRectFilled({x + 1, y + 4}, {x + w - 1, y + 28}, col(kAccent), 6);
            d->AddText(font_, 14, {x + 10, y + 8}, on == i ? col({0.08f, 0.05f, 0.03f, 1}) : col(kInk, free(i) ? 0.75f : 0.22f), text.c_str());
            x += w;
        }
    };
    const auto& sets = toolSets();
    const int s = setOf(tool_);
    const auto& tools = sets[static_cast<size_t>(s)].tools;
    std::vector<std::string> top, low;
    int on = 0;
    for (size_t i = 0; i < tools.size(); ++i) { top.push_back(info(tools[i]).name); if (tools[i] == tool_) on = static_cast<int>(i); }
    for (size_t i = 0; i < sets.size(); ++i) low.push_back(std::to_string(i + 1) + "  " + sets[i].name);
    row(sz.y - 92, top, on, [&](int i) { return work_.allows(tools[static_cast<size_t>(i)]); });
    row(sz.y - 56, low, s, [&](int i) { const auto& t = sets[static_cast<size_t>(i)].tools; return std::any_of(t.begin(), t.end(), [&](Tool k) { return work_.allows(k); }); });
}

// The list of keys in the lower right corner.
void App::keyList(const char* list, float low) {
    const std::string keys = keys::word(list);
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize, ks = font_->CalcTextSizeA(14, 9999, 0, keys.c_str());
    d->AddRectFilled({sz.x - ks.x - 48, sz.y - low - ks.y - 16}, {sz.x - 24, sz.y - low}, col(kPanel, 0.62f), 7);
    d->AddText(font_, 14, {sz.x - ks.x - 36, sz.y - low - ks.y - 8}, col(kInk, 0.85f), keys.c_str());
}

void App::drawHud(float) {
    if (bare_ && !menu_) return;
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize, mid(sz.x * 0.5f, sz.y * 0.5f);
    const float line = 17;

    // Under water everything turns green. Walking into a region shows its name for a moment.
    if (water_->depth(player_->camera(alpha_, 1.2f).pos) > 0) d->AddRectFilled({0, 0}, sz, IM_COL32(6, 52, 58, 175));
    if (!menu_ && regionTime_ < 4 && !work_.active()) {
        const float a = std::min({1.0f, regionTime_ * 2, (4 - regionTime_) * 1.5f});
        const ImVec2 t = font_->CalcTextSizeA(34, 9999, 0, region_), at{mid.x - t.x * 0.5f, sz.y * 0.17f};
        d->AddRectFilled({at.x - 22, at.y - 7}, {at.x + t.x + 22, at.y + t.y + 7}, col({0.03f, 0.04f, 0.05f, 0.6f}, a), 8);
        d->AddText(font_, 34, at, col(kInk, a), region_);
    }

    if (!menu_ && garage_->driven()) {
        drawDriving();
        if (sz.x > 760) keyList(garage_->driven()->model->fly != VehicleModel::Fly::No ? "{E}  get out\n{C}  camera\n{T}  slow motion\n{Y}  replay\n{M}  map\nTab  menu" : garage_->driven()->model->crane ? "{E}  get out\n{C}  camera\n{T}  slow motion\n{R}  cable\n{M}  map\nTab  menu" : "{E}  get out\n{C}  camera\n{T}  slow motion\n{R}  put upright\n{M}  map\nTab  menu", 24);
        if (sz.x > 760 && sz.y > 420 && user_.showMap) drawMap();
        if (slow_) centred(d, font_, 16, {mid.x, 24.0f}, col(kAccent), "SLOW MOTION");
    } else if (!menu_) {
        const ObjectId held = grabber_->held();
        const auto look = held == kNoObject ? grabber_->look(aim(alpha_), tool_ == Tool::Gravity ? Grabber::kGunReach : Grabber::kReach) : std::nullopt;
        const auto near = held == kNoObject ? pick(*physics_, aim(alpha_), 3.4f) : std::nullopt;
        const char* press = near ? district_->hint(near->object) : nullptr;                      // what the button there does
        const bool hot = look.has_value();
        if (held == kNoObject && player_->view() != Player::View::Front) {
            d->AddCircleFilled(mid, hot ? 4.0f : 2.6f, col({0, 0, 0, 1}, 0.45f), 20);
            d->AddCircleFilled(mid, hot ? 3.0f : 1.7f, hot ? col(kAccent) : col(kInk, 0.95f), 20);
            if (hot) d->AddCircle(mid, 11, col(kAccent, 0.9f), 32, 1.6f);
        }
        const ObjectId car = held == kNoObject && !press && !work_.active() ? ownVehicle(aim(alpha_)) : kNoObject;
        const Object* o = car != kNoObject ? nullptr : physics_->get(hot ? look->object : held);
        if (o) {
            const std::string name = objectName(o->desc);
            const float y = held == kNoObject ? mid.y + 24 : sz.y - 156;
            const std::string hint = keys::word(held == kNoObject ? tool_ == Tool::Hands ? "Click or {E}  pick up" : tool_ == Tool::Gravity ? "Click  pull it in" : "{E}  pick up" : grabber_->straining() ? "Too heavy to lift cleanly   |   {E}  drop" : "Click  throw   |   Hold {R}  rotate   |   Scroll  distance   |   {E}  drop");
            const float wide = std::max(font_->CalcTextSizeA(19, FLT_MAX, 0, (name + "   " + mass(physics_->bodyMass(hot ? look->object : held))).c_str()).x, font_->CalcTextSizeA(15, FLT_MAX, 0, hint.c_str()).x) * 0.5f + 14;
            d->AddRectFilled({mid.x - wide, y - 7}, {mid.x + wide, y + 47}, col({0.03f, 0.035f, 0.04f, 1}, 0.62f), 7);
            centred(d, font_, 19, {mid.x, y}, col(kInk), name + "   " + mass(physics_->bodyMass(hot ? look->object : held)));
            centred(d, font_, 15, {mid.x, y + 24}, held != kNoObject && grabber_->straining() ? col(kAccent) : col(kQuiet), hint);
        }
        auto note = [&](const std::string& top, const std::string& under) {
            const float wide = std::max(font_->CalcTextSizeA(18, FLT_MAX, 0, top.c_str()).x, font_->CalcTextSizeA(15, FLT_MAX, 0, under.c_str()).x) * 0.5f + 14;
            d->AddRectFilled({mid.x - wide, mid.y + 17}, {mid.x + wide, mid.y + (under.empty() ? 47 : 71)}, col({0.03f, 0.035f, 0.04f, 1}, 0.62f), 7);
            centred(d, font_, 18, {mid.x, mid.y + 24}, col(kInk), top);
            if (!under.empty()) centred(d, font_, 15, {mid.x, mid.y + 48}, col(kQuiet), under);
        };
        if (press) note(keys::word(press), "");
        else if (car != kNoObject) {
            const std::string_view name = physics_->objects()[car].desc.name;
            note(std::string(name == "Truck" ? "Ram truck" : name), keys::word("{E}  get in and drive"));
        }
        else if (tool_ == Tool::Scanner && !o) {
            if (const auto part = pick(*physics_, aim(alpha_), 60); part && destruction_->isStanding(part->object)) {
                const Object& q = physics_->objects()[part->object];
                char b[140];
                std::snprintf(b, sizeof b, "%d%% of its strength in use   |   %d%% damaged   |   %d joints", std::min(999, static_cast<int>(destruction_->load(part->object) * 100)),
                              static_cast<int>(destruction_->wear(part->object) * 100), destruction_->links(part->object));
                note(objectName(q.desc) + "   " + mass(q.mass), b);
            }
        } else if (tool_ == Tool::Build && ghost_ && !o) note(std::string(material(ghost_->desc.mat).name) + " " + ghost_->desc.name, ghost_->problem ? ghost_->problem : ghost_->onGround ? "Click  build it, on its own footing" : "Click  build it");
        const ObjectDesc preview = describe(item_, static_cast<MaterialId>(mat_), scale_);
        const std::string sel = objectName(preview);
        const std::string weighs = mass(material(preview.mat).density * shapeVolume(preview.shape, preview.size) * preview.fill);
        const ImVec2 a(24, sz.y - 88), b(290, sz.y - 24);
        if (!work_.active()) {                               // in a challenge there is nothing to spawn
        d->AddRectFilled(a, b, col(kPanel, 0.80f), 8);
        d->AddRectFilled({a.x, a.y + 10}, {a.x + 3, b.y - 10}, col(kAccent), 2);
        d->AddText(font_, 18, {a.x + 18, a.y + 11}, col(kInk), sel.c_str());
        d->AddText(font_, 14, {a.x + 18, a.y + 36}, col(kQuiet), (keys::word("{Z}  spawn   |   ") + weighs).c_str());
        }
        // What the use key does now.
        std::string use = info(tool_).use;
        if (tool_ == Tool::Charges) use += " " + std::to_string(breaker_->charges().size());
        if (tool_ == Tool::Gravity && grabber_->held() != kNoObject) use = "Click  launch   |   {E}  drop";
        if (tool_ == Tool::Winch && arsenal_->first()) use = "Click  the other end";
        else if (tool_ == Tool::Winch && !arsenal_->cables().empty()) use = arsenal_->reeling() ? "{R}  stop   |   {X}  take away" : "{R}  reel in   |   {X}  take away";
        if (tool_ == Tool::Booster && !arsenal_->boosters().empty()) use = "Click  stick on   |   {R}  ignite " + std::to_string(arsenal_->boosters().size());
        const ImVec2 ta(24, a.y - 74), tb(290, a.y - 10);
        d->AddRectFilled(ta, tb, col(kPanel, 0.80f), 8);
        d->AddRectFilled({ta.x, ta.y + 10}, {ta.x + 3, tb.y - 10}, col(kInk, 0.8f), 2);
        d->AddText(font_, 18, {ta.x + 18, ta.y + 11}, col(kInk), info(tool_).name);
        d->AddText(font_, 14, {ta.x + 200, ta.y + 14}, col(kQuiet), keys::word("{Q}  choose").c_str());
        d->AddText(font_, 14, {ta.x + 18, ta.y + 36}, col(kQuiet), keys::word(use).c_str());
        if (tool_ == Tool::Cutter && breaker_->cutting() > 0) {
            d->PathArcTo(mid, 16, -1.5708f, -1.5708f + 6.2832f * breaker_->cutting(), 32);
            d->PathStroke(col(kAccent), 4.0f);
        }
        const char* keys = work_.active() ? "{Q}  tools, leave\n{C}  camera\n{T}  slow motion\n{M}  map\nHold {G}  start again\nTab  menu" : "{Q}  tools, objects, record\n{C}  camera\n{T}  slow motion\n{Y}  replay\n{M}  map\nHold {G}  rebuild\nTab  menu";
        const float low = sz.x > 1180 ? 24.0f : 102.0f;         // above the two rows of tools on a narrow window
        if (sz.x > 760) keyList(keys, low);
        drawTools();
        if (sz.x > 760 && sz.y > 420 && user_.showMap) drawMap();
        drawChallenge();
        if (slow_) centred(d, font_, 16, {mid.x, work_.active() ? 146.0f : 24.0f}, col(kAccent), "SLOW MOTION");
    }
    if (!menu_) drawRecording(work_.active() ? 172.0f : 50.0f);
    if (user_.showStats && !menu_) {
        char b[240];
        const FrameStats st = renderer_->stats();
        std::snprintf(b, sizeof b, "%.0f FPS\n%.1f ms slowest frame\n%.2f ms physics\n%d moving, %d spawned\n%d of %d drawn", static_cast<double>(fps_), static_cast<double>(worst_),
                      static_cast<double>(physMs_), physics_->movingCount(), physics_->spawnedCount(), st.drawn, st.total);
        const ImVec2 t = font_->CalcTextSizeA(14, 9999, 0, b);
        d->AddRectFilled({sz.x - t.x - 48, 20}, {sz.x - 20, 34 + t.y}, col(kPanel, 0.62f), 7);
        d->AddText(font_, 14, {sz.x - t.x - 34, 27}, col(kInk, 0.92f), b);
    }
    if (messageTime_ > 0 && !message_.empty()) {
        const float fade = std::min(1.0f, messageTime_ * 2);
        if (menu_) {                                         // over the open screen, at the top
            ImDrawList* top = ImGui::GetForegroundDrawList();
            const float wide = font_->CalcTextSizeA(line, 9999, 0, message_.c_str()).x * 0.5f + 20;
            top->AddRectFilled({mid.x - wide, 14}, {mid.x + wide, 54}, IM_COL32(28, 33, 40, static_cast<int>(250 * fade)), 10);
            top->AddRect({mid.x - wide, 14}, {mid.x + wide, 54}, col(kAccent, 0.8f * fade), 10);
            centred(top, font_, line, {mid.x, 25}, col(kInk, fade), message_);
        } else centred(d, font_, line, {mid.x, sz.y * 0.80f}, col(kInk, fade), message_);
    }
}

// The quick picker, on Q: everything that is chosen often, on one screen and one click away.
void App::disasterButtons(float full) {
    constexpr int n = static_cast<int>(Disasters::Kind::Count);
    const int across = full > 620 ? 2 : 1;
    const float w = (full - 10.0f * static_cast<float>(across - 1)) / static_cast<float>(across);
    for (int i = 0; i < n; ++i) {
        if (i % across) ImGui::SameLine(0, 10);
        if (card(kDisasterPictures[i], Disasters::kNames[i], kDisasterWords[i], {w, 76}, false, {1.0f, 0.42f, 0.30f, 1})) { setMenu(false); startDisaster(static_cast<Disasters::Kind>(i)); }
    }
    ImGui::BeginDisabled(!disasters_->active() && !slides_->surging() && !(slides_->erupting() && slides_->eruptAge() < Slides::kPours));
    if (button(icon::kX, "Stop it", {full, 0})) { disasters_->stop(); slides_->calm(); slides_->quiet(); setMenu(false); say("It is dying down"); }
    ImGui::EndDisabled();
}

// One screen with a few pages. The page that was open last comes back, and what is needed quickly sits below all of them.
void App::drawPicker() {
    openScreen("picker", {1000, 640});
    if (fromHome_) {                                         // the gallery alone, from the home page
        headline("Recordings");
        ImGui::BeginChild("pick", {0, -54});
        replayButtons(ImGui::GetContentRegionAvail().x - kGutter);
        ImGui::EndChild();
        if (menu_ && button(icon::kChevronLeft, "Back to the home page", {-1, 44})) setMenu(false);
        ImGui::End();
        return;
    }
    const float full = ImGui::GetContentRegionAvail().x;
    const bool challenge = work_.active();
    if (challenge) drawChallengePicker(full);
    struct Page { Pick at; const char *picture, *name; };
    std::vector<Page> pages{{Pick::Tools, icon::kHammer, "Tools"}};
    if (!challenge) for (Page p : {Page{Pick::Vehicles, icon::kCar, "Vehicles"}, {Pick::Disasters, icon::kTornado, "Disasters"}, {Pick::Objects, icon::kBox, "Objects"}}) pages.push_back(p);
    pages.push_back({Pick::Recordings, icon::kVideo, "Recordings"});
    if (challenge && pick_ != Pick::Recordings) pick_ = Pick::Tools;
    const float tab = (full - 8 * static_cast<float>(pages.size() - 1)) / static_cast<float>(pages.size());
    for (size_t i = 0; i < pages.size(); ++i) {
        if (i) ImGui::SameLine(0, 8);
        if (button(pages[i].picture, pages[i].name, {tab, 42}, {.on = pick_ == pages[i].at})) pick_ = pages[i].at;
    }
    ImGui::Dummy({0, 2});
    ImGui::BeginChild("pick", {0, -54});
    const float wide = ImGui::GetContentRegionAvail().x - kGutter;
    auto grid = [&](int i, int across) { if (i % across) ImGui::SameLine(0, 8); return (wide - 8 * static_cast<float>(across - 1)) / static_cast<float>(across); };
    if (pick_ == Pick::Tools) {
        const auto& sets = toolSets();
        const int columns = wide < 780 ? 3 : static_cast<int>(sets.size());                       // two rows of sets on a small window
        const float cell = (wide - 10 * static_cast<float>(columns - 1)) / static_cast<float>(columns), left = ImGui::GetCursorPosX();
        float top = ImGui::GetCursorPosY(), bottom = top;
        for (int s = 0; s < static_cast<int>(sets.size()); ++s) {
            if (s && s % columns == 0) top = bottom + 8;
            ImGui::SetCursorPos({left + static_cast<float>(s % columns) * (cell + 10), top});
            ImGui::BeginGroup();
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* d = ImGui::GetWindowDrawList();
            const bool here = setOf(tool_) == s;
            d->AddRectFilled(p, {p.x + 22, p.y + 22}, here ? col(kAccent) : col(kInk, 0.12f), 6);
            centred(d, font_, 14, {p.x + 11, p.y + 4}, here ? col(kOnAccent) : col(kInk), std::to_string(s + 1));
            d->AddText(font_, 16, {p.x + 31, p.y + 3}, here ? col(kInk) : col(kQuiet), sets[static_cast<size_t>(s)].name);
            ImGui::Dummy({cell, 24});
            for (Tool t : sets[static_cast<size_t>(s)].tools) {
                ImGui::BeginDisabled(!work_.allows(t));
                if (button(pictureOf(t), info(t).name, {cell, 42}, {.on = tool_ == t, .left = true})) {
                    take(t);
                    if (tool_ == Tool::Build) pick_ = Pick::Objects;              // the builder still needs a piece
                    else setMenu(false);
                }
                ImGui::EndDisabled();
            }
            ImGui::EndGroup();
            bottom = std::max(bottom, ImGui::GetCursorPosY());
        }
        ImGui::SetCursorPos({left, bottom + 6});
        ImGui::PushTextWrapPos(left + wide);
        ImGui::TextColored(kInk, "%s", info(tool_).name);
        ImGui::TextColored(kQuiet, "%s", keys::word(info(tool_).about).c_str());
        ImGui::PopTextWrapPos();
        if (!challenge) {
            ImGui::Dummy({0, 6});
            if (button(icon::kTrophy, ("Challenges and awards,  " + std::to_string(career_.stars()) + " stars").c_str(), {0, 0})) openBoard(Board::List);
        }
    } else if (pick_ == Pick::Vehicles) {
        ImGui::TextColored(kQuiet, "Pick one and you sit in a new one, as often as you like. Planes start on a runway, boats on the water.");
        using K = VehicleKind;
        const std::pair<const char*, std::vector<K>> sets[] = {{"Planes and helicopter", {K::Stealth, K::Bomber, K::Jet, K::Airliner, K::Helicopter}},
                                                               {"Machines", {K::Tank, K::Crane, K::Bulldozer, K::RamTruck, K::RocketTruck}},
                                                               {"Cars, trucks and a boat", {K::Racer, K::Car, K::PoliceCar, K::Ambulance, K::FireTruck, K::Bus, K::Boat}}};
        for (const auto& [name, kinds] : sets) {
            title(name);
            for (int i = 0; i < static_cast<int>(kinds.size()); ++i) {
                const K kind = kinds[static_cast<size_t>(i)];
                const VehicleModel& m = vehicleModel(kind);
                const float w = grid(i, wide < 700 ? 1 : wide < 860 ? 2 : 3);
                if (card(pictureOf(kind), m.name, keys::word(m.about).c_str(), {w, 70})) { setMenu(false); bring(kind); }
            }
        }
        if (button(icon::kPlaneTakeoff, "Go to the runway", {0, 0})) for (const auto& p : district_->places()) if (std::string_view(p.name) == "Runway") { travel(District::Place(p)); break; }
    } else if (pick_ == Pick::Disasters) {
        ImGui::TextColored(kQuiet, "%s", keys::word("They start where you look. Hold {G} afterwards to rebuild everything.").c_str());
        disasterButtons(wide);
        slider("Strength", &disasters_->power, 0.3f, 3.0f, "%.1f x", 1.0f);
    } else if (pick_ == Pick::Objects) {
        const int across = wide < 700 ? 3 : 5;
        title(keys::word("Shape. {Z} puts one in front of you").c_str());
        const auto items = spawnCatalogue();
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            const float w = grid(i, across);
            if (choice(items[static_cast<size_t>(i)].name, item_ == i, {w, 40})) item_ = i;
        }
        title("Material, for objects and for the builder");
        for (int i = 0; i < kMaterialCount; ++i) {
            const float w = grid(i, across - 1);
            if (choice(material(static_cast<MaterialId>(i)).name, mat_ == i, {w, 40})) mat_ = i;
        }
        title("Building piece. Takes the builder in hand");
        for (int i = 0; i < Builder::Count; ++i) {
            const float w = grid(i, 4);
            if (choice(Builder::kNames[i], tool_ == Tool::Build && builder_->piece == i, {w, 40})) { builder_->piece = i; take(Tool::Build); }
        }
    } else {
        replayButtons(wide);
    }
    ImGui::EndChild();
    if (!menu_ || show_) { ImGui::End(); return; }
    const float third = (full - 16) / 3;
    const bool taping = recorder_.taping();
    if (button(taping ? icon::kSquare : icon::kCircle, taping ? ("Stop recording,  " + clockTime(recorder_.tapeSeconds())).c_str() : "Start recording", {third, 44}, {.on = taping, .tone = {1.0f, 0.36f, 0.30f, 1}})) {
        if (taping) { const bool kept = recorder_.stopTape(); justTaped_ = kept; pick_ = Pick::Recordings; if (!kept) say("Too short to keep"); else askToSave(recorder_.tapes().back(), recorder_.tapes().back()->name); } else startRecording();
    }
    ImGui::SameLine(0, 8);
    if (button(icon::kHistory, "Watch the last minute", {third, 44})) openReplay(kLast);
    ImGui::SameLine(0, 8);
    if (button(icon::kPlay, "Back to the game", {third, 44}, {.on = true})) setMenu(false);
    ImGui::End();
}

void App::drawMenu() {
    if (board_ == Board::List) { drawBoard(); return; }
    if (board_ == Board::Result) { drawResult(); return; }
    if (quick_) { drawPicker(); return; }
    if (map_) { drawWorldMap(); return; }
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    openScreen("menu", {1060, 700});
    ImGui::PopStyleVar();
    const ImVec2 size = ImGui::GetWindowSize(), corner = ImGui::GetWindowPos();
    const bool narrow = size.x < 700;
    const float rail = narrow ? 64 : 226;
    ImGui::GetWindowDrawList()->AddRectFilled(corner, {corner.x + rail, corner.y + size.y}, col(kRail), 14, ImDrawFlags_RoundCornersLeft);

    // The rail: where to go, always in the same place.
    struct Entry { Page page; const char *picture, *name, *about; };
    static constexpr Entry entries[] = {{Page::Tools, icon::kHammer, "Tools", "What you hold, and how hard it hits"}, {Page::Spawn, icon::kBox, "Objects", "Make a block of anything and put it into the world"},
                                        {Page::World, icon::kGlobe, "World", "Time, weather, disasters and buildings"}, {Page::Physics, icon::kOrbit, "Physics", "Gravity, time and friction"},
                                        {Page::Graphics, icon::kMonitor, "Graphics", "How it looks, and how fast it runs"}, {Page::Controls, icon::kKeyboard, "Controls", "Every key: click one to change it"}};
    ImGui::SetCursorPos({12, 16});
    ImGui::BeginChild("rail", {rail - 20, size.y - 28}, 0, ImGuiWindowFlags_NoBackground);
    const float in = ImGui::GetContentRegionAvail().x;
    const float step = std::clamp((size.y - 28 - 165) / 11, 30.0f, 49.0f), gap = step > 45 ? 9.0f : 4.0f, row = step - gap;        // all of it fits, also in a low window
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8, gap});
    auto word = [&](const char* s) { return narrow ? std::string("##") + s : std::string(s); };
    if (!narrow) {
        ImGui::SetCursorPosX(12);
        headline("FRACTURE", 25);
        ImGui::SetCursorPosX(12);
        ImGui::PushFont(nullptr, 13);
        ImGui::TextColored(kQuiet, "Paused   %s", FRACTURE_VERSION);
        ImGui::PopFont();
        ImGui::Dummy({0, 4});
    }
    if (button(icon::kPlay, word("Continue").c_str(), {in, 44}, {.on = true, .left = !narrow})) setMenu(false);
    ImGui::Dummy({0, 6});
    for (const Entry& e : entries) {
        const ImVec2 p = ImGui::GetCursorScreenPos();
        const bool on = page_ == e.page;
        if (on) { ImGui::GetWindowDrawList()->AddRectFilled(p, {p.x + in, p.y + row}, col(kInk, 0.10f), 8); ImGui::GetWindowDrawList()->AddRectFilled({p.x, p.y + row * 0.25f}, {p.x + 3, p.y + row * 0.75f}, col(kAccent), 2); }
        if (button(e.picture, word(e.name).c_str(), {in, row}, {.left = !narrow, .bare = true})) page_ = e.page;
    }
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY() + 8, size.y - 28 - (narrow ? 4 : 5) * step + gap));
    if (button(icon::kMap, word("Map").c_str(), {in, row}, {.left = !narrow, .bare = true})) { ImGui::PopStyleVar(); ImGui::EndChild(); ImGui::End(); openMap(); return; }
    if (button(icon::kVideo, word("Recordings").c_str(), {in, row}, {.left = !narrow, .bare = true})) { ImGui::PopStyleVar(); ImGui::EndChild(); ImGui::End(); openGallery(); return; }
    if (button(icon::kTrophy, word("Challenges").c_str(), {in, row}, {.left = !narrow, .bare = true})) { ImGui::PopStyleVar(); ImGui::EndChild(); ImGui::End(); openBoard(Board::List); return; }
    if (!narrow && button(web::isFullscreen() ? icon::kMinimize : icon::kMaximize, web::isFullscreen() ? "Leave full screen" : "Full screen", {in, row}, {.left = true, .bare = true})) web::fullscreen(!web::isFullscreen());
    if (button(icon::kLogOut, word(work_.active() ? "Leave the challenge" : "Exit to home page").c_str(), {in, row}, {.left = !narrow, .bare = true})) { ImGui::PopStyleVar(); ImGui::EndChild(); ImGui::End(); goHome(); return; }
    ImGui::PopStyleVar();
    ImGui::EndChild();

    ImGui::SetCursorPos({rail + 24, 18});
    ImGui::BeginChild("side", {size.x - rail - 34, size.y - 34}, 0, ImGuiWindowFlags_NoBackground);
    const Entry& open = *std::find_if(std::begin(entries), std::end(entries), [&](const Entry& e) { return e.page == page_; });
    headline(open.name);
    ImGui::TextColored(kQuiet, "%s", open.about);
    ImGui::Dummy({0, 2});
    ImGui::BeginChild("page", {0, -52});
    const float full = ImGui::GetContentRegionAvail().x - kGutter;

    if (work_.active() && page_ != Page::Graphics && page_ != Page::Controls) {
        title("In a challenge");
        ImGui::PushTextWrapPos(full);
        ImGui::Text("This is \"%s\". Tool power, spawning, gravity and travel belong to free play, and come back when it is over.", work_.challenge()->name);
        ImGui::PopTextWrapPos();
        ImGui::Dummy({0, 6});
        if (choice("Leave this challenge", false, {full, 0})) leaveChallenge();
    } else if (page_ == Page::Tools) {
        const int across = full > 620 ? 4 : 3;
        for (const ToolSet& set : toolSets()) {
            int i = 0;
            for (Tool t : set.tools) {
                if (i++ % across) ImGui::SameLine(0, 8);
                if (button(pictureOf(t), info(t).name, {(full - 8 * static_cast<float>(across - 1)) / static_cast<float>(across), 38}, {.on = tool_ == t, .left = true})) take(t);
            }
        }
        ImGui::PushTextWrapPos(full);
        ImGui::TextColored(kQuiet, "%s", keys::word(info(tool_).about).c_str());
        ImGui::PopTextWrapPos();
        title("Power");
        slider("Hammer force", &breaker_->hammerForce, 0.25f, 5.0f, "%.2f x", Power::hammer);
        slider("Charge size", &breaker_->chargeSize, 0.5f, 8.0f, "%.1f kg", Power::charge);
        slider("Guns, rockets, bombs, boosters, winches", &arsenal_->power, 0.25f, 5.0f, "%.2f x", 1.0f);
        slider("How easily things break", &destruction_->energyScale, 0.25f, 4.0f, "%.2f x", 1.0f);
        slider("Wait between charges", &breaker_->fuseGap, 0.0f, 1.5f, "%.2f s", 0.09f);
        title("Builder");
        for (int i = 0; i < Builder::Count; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(Builder::kNames[i], builder_->piece == i, {(full - 24) / 4, 0})) { builder_->piece = i; tool_ = Tool::Build; }
        }
    } else if (page_ == Page::Spawn) {
        title("Shape");
        const auto items = spawnCatalogue();
        const float w = (full - 16) / 3;
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            if (i % 3) ImGui::SameLine(0, 8);
            if (choice(items[static_cast<size_t>(i)].name, item_ == i, {w, 0})) item_ = i;
        }
        title("Material");
        const float w4 = (full - 24) / 4;
        for (int i = 0; i < kMaterialCount; ++i) {
            if (i % 4) ImGui::SameLine(0, 8);
            if (choice(material(static_cast<MaterialId>(i)).name, mat_ == i, {w4, 0})) mat_ = i;
        }
        title("Size");
        slider("Scale", &scale_, 0.5f, 3.0f, "%.2f x", 1.0f);
        const ObjectDesc p = describe(item_, static_cast<MaterialId>(mat_), scale_);
        const Material& m = material(p.mat);
        ImGui::Dummy({0, 4});
        ImGui::Text("%.2f x %.2f x %.2f m,  %s", static_cast<double>(p.size.x), static_cast<double>(p.size.y), static_cast<double>(p.size.z), mass(m.density * shapeVolume(p.shape, p.size) * p.fill).c_str());
        ImGui::TextColored(kQuiet, "Density %.0f kg/m3   Friction %.2f   Bounce %.2f", static_cast<double>(m.density), static_cast<double>(m.friction), static_cast<double>(m.restitution));
        ImGui::Dummy({0, 6});
        if (choice("Spawn in front of me", true, {full, 0})) {
            const Grabber::Aim a = aim(alpha_);
            spawnAt(*physics_, item_, static_cast<MaterialId>(mat_), scale_, a.eye, a.dir, player_->yaw());
        }
        ImGui::TextColored(kQuiet, "%d of %d spawned. The oldest is removed after that.", physics_->spawnedCount(), Physics::kMaxSpawned);
    } else if (page_ == Page::Physics) {
        title("World");
        slider("Gravity", &phys_.gravity, 0.0f, 30.0f, "%.2f m/s2", 9.81f);
        const float w = (full - 24) / 4;
        const std::pair<const char*, float> worlds[] = {{"None", 0}, {"Moon", 1.62f}, {"Earth", 9.81f}, {"Jupiter", 24.79f}};
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(worlds[i].first, phys_.gravity == worlds[i].second, {w, 0})) phys_.gravity = worlds[i].second;
        }
        slider("Time speed", &phys_.timeScale, 0.05f, 2.0f, "%.2f x", 1.0f);
        slider("Friction", &phys_.frictionScale, 0.0f, 3.0f, "%.2f x", 1.0f);
        slider("Bounce", &phys_.bounceScale, 0.0f, 3.0f, "%.2f x", 1.0f);
        title("Object grabber");
        slider("Strength", &grabber_->strength, 1.0f, 100.0f, "%.1f x", 1.0f, ImGuiSliderFlags_Logarithmic);
        ImGui::TextColored(kQuiet, "Can lift about %s", mass(Grabber::kBaseForce * grabber_->strength / std::max(phys_.gravity, 0.5f)).c_str());
    } else if (page_ == Page::Graphics) {
        GraphicsSettings& g = user_.gfx;
        title("Quality");
        struct Preset { const char* name; int msaa, shadow; bool ao, fine; float scale; int debris; };
        const Preset ps[] = {{"Low", 1, 1024, false, false, 0.8f, 300}, {"Medium", 2, 1024, false, true, 1, 500}, {"High", 4, 2048, true, true, 1, 800}};
        const float w = (full - 16) / 3;
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, 8);
            const int ms = std::min(ps[i].msaa, renderer_->maxMsaa());
            const bool on = g.msaa == ms && g.shadowSize == ps[i].shadow && g.ambientOcclusion == ps[i].ao && g.fine == ps[i].fine && g.renderScale == ps[i].scale && user_.debris == ps[i].debris;
            if (choice(ps[i].name, on, {w, 0})) { g.msaa = ms; g.shadowSize = ps[i].shadow; g.ambientOcclusion = ps[i].ao; g.fine = ps[i].fine; g.renderScale = ps[i].scale; user_.debris = ps[i].debris; }
        }
        title("Edge smoothing");
        const std::pair<const char*, int> aa[] = {{"Basic", 1}, {"2x", 2}, {"4x", 4}};
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, 8);
            ImGui::BeginDisabled(aa[i].second > renderer_->maxMsaa());
            ImGui::PushID(i);
            if (choice(aa[i].first, g.msaa == aa[i].second, {w, 0})) g.msaa = aa[i].second;
            ImGui::PopID();
            ImGui::EndDisabled();
        }
        title("Shadow detail");
        const std::pair<const char*, int> sh[] = {{"Standard", 1024}, {"Sharp", 2048}};
        for (int i = 0; i < 2; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(sh[i].first, g.shadowSize == sh[i].second, {(full - 8) / 2, 0})) g.shadowSize = sh[i].second;
        }
        ImGui::Dummy({0, 4});
        ImGui::Checkbox("Blades of grass", &g.grass);
        ImGui::Checkbox("Contact shading", &g.ambientOcclusion);
        ImGui::SameLine(full * 0.5f);
        ImGui::Checkbox("Fine textures", &g.fine);
        ImGui::Checkbox("Show FPS", &user_.showStats);
        ImGui::SameLine(full * 0.5f);
        bool fs = web::isFullscreen();
        if (ImGui::Checkbox("Full screen", &fs)) web::fullscreen(fs);
        ImGui::Checkbox("Show the map", &user_.showMap);
        ImGui::Checkbox("Keep it smooth: lower the sharpness when it is slow", &user_.autoScale);
        slider("Sharpness", &g.renderScale, 0.4f, 1.0f, "%.2f x", 0.8f);
        float pieces = static_cast<float>(user_.debris);
        slider("Loose pieces kept", &pieces, 100, 1200, "%.0f", 300);
        user_.debris = static_cast<int>(pieces);
        slider("Brightness", &g.brightness, 0.4f, 2.0f, "%.2f x", 1.0f);
        slider("Glow", &g.bloom, 0.0f, 0.4f, "%.2f", 0.10f);
        slider("Field of view", &user_.fov, 55, 110, "%.0f", 75);
        ImGui::TextColored(kQuiet, "%s", renderer_->gpuName().c_str());
    } else if (page_ == Page::World) {
        title("Time of day");
        char label[32];
        std::snprintf(label, sizeof label, "%02d:%02d", static_cast<int>(hour_), static_cast<int>((hour_ - std::floor(hour_)) * 60));
        ImGui::SetNextItemWidth(-kGutter);
        bar("##hour", &hour_, 0, 23.99f, label);
        const float w = (full - 24) / 4;
        const std::pair<const char*, float> times[] = {{"Dawn", 6.3f}, {"Morning", 9.4f}, {"Noon", 12.0f}, {"Evening", 17.6f}};
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(times[i].first, std::abs(hour_ - times[i].second) < 0.02f, {w, 0})) hour_ = times[i].second;
        }
        ImGui::Checkbox("Day passes, one hour a minute", &dayCycle_);
        title("Weather");
        for (int k = 0; k < static_cast<int>(WeatherKind::Count); ++k) {
            if (k % 3) ImGui::SameLine(0, 8);
            if (button(kWeatherPictures[k], Weather::kNames[k], {(full - 16) / 3, 40}, {.on = static_cast<int>(weather_->kind()) == k})) weather_->set(static_cast<WeatherKind>(k));
        }
        ImGui::Checkbox("Weather changes by itself", &weather_->changes);
        slider("Strength of the wind", &weather_->force, 0.0f, 5.0f, "%.1f x", 1.0f);
        title("Disasters");
        ImGui::BeginDisabled(work_.active());
        disasterButtons(full);
        ImGui::EndDisabled();
        slider("Strength of disasters", &disasters_->power, 0.3f, 3.0f, "%.1f x", 1.0f);
        title("Golden gears");
        ImGui::PushTextWrapPos(full);
        ImGui::Text("%d of %d found", static_cast<int>(career_.found.size()), static_cast<int>(District::finds().size()));
        ImGui::TextColored(kQuiet, "Five are hidden in Harbor Bay, five in Green Valley, five in the city and the district. Look inside buildings, on board, high up and under water.");
        ImGui::PopTextWrapPos();
        title("Buildings");
        const auto& sites = destruction_->sites();
        for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
            if (!sites[i].planned || sites[i].small) continue;
            ImGui::PushID(static_cast<int>(i));
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(sites[i].name.c_str());
            ImGui::SameLine(190);
            ImGui::TextColored(kQuiet, "%d of %d whole", whole_[i], sites[i].planned);
            ImGui::SameLine(full - 90);
            ImGui::BeginDisabled(whole_[i] == sites[i].planned);
            if (choice("Rebuild", false, {90, 0})) { destruction_->rebuild(static_cast<int>(i)); recount_ = 0; if (i < lowest_.size()) lowest_[i] = sites[i].planned; losses_.clear(); }
            ImGui::EndDisabled();
            ImGui::PopID();
        }
        ImGui::Dummy({0, 4});
        if (choice("Rebuild everything", false, {full, 0})) reset();
        ImGui::TextColored(kQuiet, "Puts every object back and removes what you added.");
    } else {
        drawKeys(full);
        title("Looking around");
        slider("Sensitivity", &user_.sensitivity, 0.1f, 4.0f, "%.2f x", 1.0f);
        ImGui::Checkbox("Invert up and down", &user_.invertY);
    }
    ImGui::EndChild();
    float loud = user_.volume * 100;
    if (button(user_.muted ? icon::kVolumeX : icon::kVolume2, "##Mute", {46, 36}, {.on = user_.muted})) user_.muted = !user_.muted;
    ImGui::SameLine(0, 10);
    ImGui::SetNextItemWidth(-kGutter);
    if (bar("##volume", &loud, 0, 100, user_.muted ? "Sound off" : "Sound  %.0f %%")) { user_.volume = loud / 100; user_.muted = false; }
    ImGui::EndChild();
    ImGui::End();
}
} // namespace fr
