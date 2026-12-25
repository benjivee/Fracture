#include "font_ttf.h"
#include "game/app.h"
#include "game/look.h"
#include "platform/web.h"
#include <algorithm>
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
void slider(const char* label, float* v, float lo, float hi, const char* fmt, float standard, ImGuiSliderFlags f = 0) {
    ImGui::PushID(label);
    ImGui::TextUnformatted(label);
    const float button = ImGui::CalcTextSize("Default").x + 2 * ImGui::GetStyle().FramePadding.x;
    ImGui::SameLine(ImGui::GetContentRegionAvail().x - kGutter - button);
    ImGui::BeginDisabled(*v == standard);
    if (ImGui::SmallButton("Default")) *v = standard;
    ImGui::EndDisabled();
    ImGui::SetNextItemWidth(-kGutter);
    ImGui::SliderFloat("##v", v, lo, hi, fmt, f | ImGuiSliderFlags_AlwaysClamp);
    ImGui::PopID();
}
} // namespace

void App::styleUi() {
    ImGuiIO& io = ImGui::GetIO();
    ImFontConfig fc;
    fc.FontDataOwnedByAtlas = false;
    font_ = io.Fonts->AddFontFromMemoryTTF(const_cast<unsigned char*>(font_ttf), sizeof font_ttf, 17.0f, &fc);
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = {22, 18};
    s.FramePadding = {12, 8};
    s.ItemSpacing = {8, 9};
    s.WindowRounding = 10;
    s.FrameRounding = 6;
    s.GrabRounding = 5;
    s.GrabMinSize = 16;
    s.WindowBorderSize = 1;
    s.ScrollbarSize = 10;
    ImVec4* c = s.Colors;
    c[ImGuiCol_Text] = kInk;
    c[ImGuiCol_TextDisabled] = kQuiet;
    c[ImGuiCol_WindowBg] = kPanel;
    c[ImGuiCol_Border] = c[ImGuiCol_Separator] = kLine;
    c[ImGuiCol_FrameBg] = c[ImGuiCol_Button] = kField;
    c[ImGuiCol_FrameBgHovered] = c[ImGuiCol_ButtonHovered] = kFieldHot;
    c[ImGuiCol_FrameBgActive] = c[ImGuiCol_ButtonActive] = {1, 1, 1, 0.18f};
    c[ImGuiCol_SliderGrab] = c[ImGuiCol_SliderGrabActive] = c[ImGuiCol_CheckMark] = kAccent;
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
    for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
        if (!sites[i].planned || sites[i].small || sites[i].lo.x > hi.x || sites[i].hi.x < lo.x || sites[i].lo.y > hi.y || sites[i].hi.y < lo.y) continue;
        const float left = static_cast<float>(whole_[i]) / static_cast<float>(sites[i].planned);
        const ImU32 c = left > 0.985f ? IM_COL32(205, 214, 222, 235) : left > 0.5f ? IM_COL32(255, 176, 60, 240) : IM_COL32(225, 62, 36, 240);
        ImVec2 p = at(sites[i].lo), q = at(sites[i].hi);
        q = {std::max(q.x, p.x + 3), std::max(q.y, p.y + 3)};
        d->AddRectFilled(p, q, c, 1);
        if (work_.active() && work_.target(i)) d->AddRect({p.x - 4, p.y - 4}, {q.x + 4, q.y + 4}, IM_COL32(90, 190, 255, 255), 2, 0, 2.4f);
        else if (static_cast<int>(i) == near_) d->AddRect({p.x - 2, p.y - 2}, {q.x + 2, q.y + 2}, col(kAccent), 2, 0, 1.6f);
    }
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
void App::keyList(const char* keys, float low) {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize, ks = font_->CalcTextSizeA(14, 9999, 0, keys);
    d->AddRectFilled({sz.x - ks.x - 48, sz.y - low - ks.y - 16}, {sz.x - 24, sz.y - low}, col(kPanel, 0.62f), 7);
    d->AddText(font_, 14, {sz.x - ks.x - 36, sz.y - low - ks.y - 8}, col(kInk, 0.85f), keys);
}

void App::drawHud(float) {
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
        if (sz.x > 760) keyList(garage_->driven()->model->fly != VehicleModel::Fly::No ? "E  get out\nC  camera\nT  slow motion\nY  replay\nM  map\nTab  menu" : garage_->driven()->model->crane ? "E  get out\nC  camera\nT  slow motion\nR  cable\nM  map\nTab  menu" : "E  get out\nC  camera\nT  slow motion\nR  put upright\nM  map\nTab  menu", 24);
        if (sz.x > 760 && sz.y > 420 && user_.showMap) drawMap();
        if (slow_) centred(d, font_, 16, {mid.x, 24.0f}, col(kAccent), "SLOW MOTION");
    } else if (!menu_) {
        const ObjectId held = grabber_->held();
        const auto look = held == kNoObject ? grabber_->look(aim(alpha_), tool_ == Tool::Gravity ? Grabber::kGunReach : Grabber::kReach) : std::nullopt;
        const auto near = held == kNoObject ? pick(*physics_, aim(alpha_), 3.4f) : std::nullopt;
        const char* press = near ? district_->hint(near->object) : nullptr;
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
            const char* hint = held == kNoObject ? tool_ == Tool::Hands ? "Click or E  pick up" : tool_ == Tool::Gravity ? "Click  pull it in" : "E  pick up" : grabber_->straining() ? "Too heavy to lift cleanly   |   E  drop" : "Click  throw   |   Hold R  rotate   |   Scroll  distance   |   E  drop";
            const float wide = std::max(font_->CalcTextSizeA(19, FLT_MAX, 0, (name + "   " + mass(physics_->bodyMass(hot ? look->object : held))).c_str()).x, font_->CalcTextSizeA(15, FLT_MAX, 0, hint).x) * 0.5f + 14;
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
        if (press) note(press, "");
        else if (car != kNoObject) {
            const std::string_view name = physics_->objects()[car].desc.name;
            note(std::string(name == "Truck" ? "Ram truck" : name), "E  get in and drive");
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
        d->AddText(font_, 14, {a.x + 18, a.y + 36}, col(kQuiet), ("Z  spawn   |   " + weighs).c_str());
        }
        // What the use key does now.
        std::string use = info(tool_).use;
        if (tool_ == Tool::Charges) use += " " + std::to_string(breaker_->charges().size());
        if (tool_ == Tool::Gravity && grabber_->held() != kNoObject) use = "Click  launch   |   E  drop";
        if (tool_ == Tool::Winch && arsenal_->first()) use = "Click  the other end";
        else if (tool_ == Tool::Winch && !arsenal_->cables().empty()) use = arsenal_->reeling() ? "R  stop   |   X  take away" : "R  reel in   |   X  take away";
        if (tool_ == Tool::Booster && !arsenal_->boosters().empty()) use = "Click  stick on   |   R  ignite " + std::to_string(arsenal_->boosters().size());
        const ImVec2 ta(24, a.y - 74), tb(290, a.y - 10);
        d->AddRectFilled(ta, tb, col(kPanel, 0.80f), 8);
        d->AddRectFilled({ta.x, ta.y + 10}, {ta.x + 3, tb.y - 10}, col(kInk, 0.8f), 2);
        d->AddText(font_, 18, {ta.x + 18, ta.y + 11}, col(kInk), info(tool_).name);
        d->AddText(font_, 14, {ta.x + 200, ta.y + 14}, col(kQuiet), "Q  choose");
        d->AddText(font_, 14, {ta.x + 18, ta.y + 36}, col(kQuiet), use.c_str());
        if (tool_ == Tool::Cutter && breaker_->cutting() > 0) {
            d->PathArcTo(mid, 16, -1.5708f, -1.5708f + 6.2832f * breaker_->cutting(), 32);
            d->PathStroke(col(kAccent), 4.0f);
        }
        const char* keys = work_.active() ? "Q  tools, leave\nC  camera\nT  slow motion\nM  map\nHold G  start again\nTab  menu" : "Q  tools, objects, record\nC  camera\nT  slow motion\nY  replay\nM  map\nHold G  rebuild\nTab  menu";
        const float low = sz.x > 1180 ? 24.0f : 102.0f;         // above the two rows of tools on a narrow window
        if (sz.x > 760) keyList(keys, low);
        drawTools();
        if (sz.x > 760 && sz.y > 420 && user_.showMap) drawMap();
        drawChallenge();
        if (slow_) centred(d, font_, 16, {mid.x, work_.active() ? 146.0f : 24.0f}, col(kAccent), "SLOW MOTION");
    }
    if (!menu_) drawRecording(work_.active() ? 172.0f : 50.0f);
    if (user_.showStats) {
        char b[240];
        const FrameStats st = renderer_->stats();
        std::snprintf(b, sizeof b, "%.0f FPS\n%.1f ms slowest frame\n%.2f ms physics\n%d moving, %d spawned\n%d of %d drawn", static_cast<double>(fps_), static_cast<double>(worst_),
                      static_cast<double>(physMs_), physics_->movingCount(), physics_->spawnedCount(), st.drawn, st.total);
        const ImVec2 t = font_->CalcTextSizeA(14, 9999, 0, b);
        d->AddRectFilled({sz.x - t.x - 48, 20}, {sz.x - 20, 34 + t.y}, col(kPanel, 0.62f), 7);
        d->AddText(font_, 14, {sz.x - t.x - 34, 27}, col(kInk, 0.92f), b);
    }
    if (messageTime_ > 0 && !message_.empty()) centred(d, font_, line, {mid.x, sz.y * 0.80f}, col(kInk, std::min(1.0f, messageTime_ * 2)), message_);
}

// The quick picker, on Q: everything that is chosen often, on one screen and one click away.
void App::disasterButtons(float full) {
    constexpr int n = static_cast<int>(Disasters::Kind::Count);
    const float w = (full - 8.0f * n) / (n + 1);
    auto note = [&](int i) { const ImVec2 p = ImGui::GetCursorScreenPos(); disasterAt_[static_cast<size_t>(i)] = {static_cast<int>(p.x + w * 0.5f), static_cast<int>(p.y + 14)}; };
    for (int i = 0; i < n; ++i) {
        if (i) ImGui::SameLine(0, 8);
        note(i);
        if (choice(Disasters::kNames[i], false, {w, 0})) { setMenu(false); startDisaster(static_cast<Disasters::Kind>(i)); }
    }
    ImGui::SameLine(0, 8);
    note(n);
    ImGui::BeginDisabled(!disasters_->active());
    if (choice("Stop it", false, {w, 0})) { disasters_->stop(); setMenu(false); say("It is dying down"); }
    ImGui::EndDisabled();
}

void App::drawPicker() {
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, sz, IM_COL32(4, 6, 9, 90));
    ImGui::SetNextWindowPos({sz.x * 0.5f, sz.y * 0.5f}, 0, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(960.0f, sz.x - 24), 0});
    ImGui::SetNextWindowSizeConstraints({0, 0}, {sz.x, sz.y - 16});
    ImGui::Begin("picker", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    const float full = ImGui::GetContentRegionAvail().x, cells = full < 800 ? 5.0f : 10.0f, quarter = (full - 8 * (cells - 1)) / cells;
    auto row = [&](int i) { if (i % static_cast<int>(cells)) ImGui::SameLine(0, 8); };
    if (work_.active()) drawChallengePicker(full);
    else {
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8, 13});
        if (choice(("Challenges and awards      " + std::to_string(career_.stars()) + " stars").c_str(), false, {full, 0})) openBoard(Board::List);
        ImGui::PopStyleVar();
        ImGui::Dummy({0, 2});
    }
    const auto& sets = toolSets();
    const int columns = full < 800 ? 3 : static_cast<int>(sets.size());      // two rows of sets on a small window
    const float cell = (full - 8 * static_cast<float>(columns - 1)) / static_cast<float>(columns);
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4, 8});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {8, 6});
    const float left = ImGui::GetCursorPosX();
    float top = ImGui::GetCursorPosY(), bottom = top;
    for (int s = 0; s < static_cast<int>(sets.size()); ++s) {
        if (s && s % columns == 0) top = bottom;
        ImGui::SetCursorPos({left + static_cast<float>(s % columns) * (cell + 8), top});
        ImGui::BeginGroup();
        ImGui::TextColored(setOf(tool_) == s ? kAccent : kQuiet, "%d  %s", s + 1, sets[static_cast<size_t>(s)].name);
        for (Tool t : sets[static_cast<size_t>(s)].tools) {
            ImGui::BeginDisabled(!work_.allows(t));
            if (choice(info(t).name, tool_ == t, {cell, 0})) {
                take(t);
                if (tool_ != Tool::Build) setMenu(false);     // the builder still needs a piece
            }
            ImGui::EndDisabled();
        }
        ImGui::EndGroup();
        bottom = std::max(bottom, ImGui::GetCursorPosY());
    }
    // The space under the short lists on the right holds the vehicles. A small window gives them rows of their own.
    if (!work_.active()) {
        const bool wide = columns == static_cast<int>(sets.size());
        const float x = left + (wide ? 4 * (cell + 8) : 0), room = wide ? 2 * cell + 8 : full, w = (room - 16) / 3;
        ImGui::SetCursorPos({x, wide ? top + (bottom - top) * 0.60f : bottom + 6});
        ImGui::BeginGroup();
        ImGui::TextColored(kQuiet, "Vehicles: get in a new one");
        for (int i = 0; i < static_cast<int>(VehicleKind::Count); ++i) {
            if (i % 3) ImGui::SameLine(0, 8);
            const char* name = vehicleModel(static_cast<VehicleKind>(i)).name;
            if (static_cast<VehicleKind>(i) == VehicleKind::Crane) name = "Crane";   // the full name is wider than the button
            if (choice(name, false, {w, 0})) { setMenu(false); bring(static_cast<VehicleKind>(i)); }
        }
        ImGui::EndGroup();
        bottom = std::max(bottom, ImGui::GetCursorPosY());
    }
    {                                                        // the replays, under the short lists on the left
        const bool wide = columns == static_cast<int>(sets.size());
        ImGui::SetCursorPos({left, wide ? top + (bottom - top) * 0.75f : bottom + 6});
        ImGui::BeginGroup();
        ImGui::TextColored(kQuiet, "Record, and watch it again from any side");
        replayButtons(wide ? 3 * cell + 16 : full);
        ImGui::EndGroup();
        bottom = std::max(bottom, ImGui::GetCursorPosY());
    }
    ImGui::SetCursorPos({left, bottom});
    ImGui::PopStyleVar(2);
    if (!work_.active()) { title("DISASTERS"); disasterButtons(full); }
    if (work_.active()) {
    } else if (tool_ == Tool::Build) {
        title("PIECE TO BUILD");
        for (int i = 0; i < Builder::Count; ++i) {
            row(i);
            if (choice(Builder::kNames[i], builder_->piece == i, {quarter, 0})) builder_->piece = i;
        }
    } else {
        title("OBJECT TO SPAWN");
        const auto items = spawnCatalogue();
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            row(i);
            if (choice(items[static_cast<size_t>(i)].name, item_ == i, {quarter, 0})) item_ = i;
        }
    }
    if (!work_.active()) title("MATERIAL");
    if (!work_.active()) for (int i = 0; i < kMaterialCount; ++i) {
        row(i);
        if (choice(material(static_cast<MaterialId>(i)).name, mat_ == i, {quarter, 0})) mat_ = i;
    }
    ImGui::Dummy({0, 4});
    if (choice("Back to the game   (Q)", true, {full, 0})) setMenu(false);
    ImGui::End();
}

void App::drawMenu() {
    if (board_ == Board::List) { drawBoard(); return; }
    if (board_ == Board::Result) { drawResult(); return; }
    if (quick_) { drawPicker(); return; }
    if (map_) { drawWorldMap(); return; }
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, sz, IM_COL32(4, 6, 9, 90));
    ImGui::SetNextWindowPos({12, 12});
    ImGui::SetNextWindowSize({std::min(470.0f, sz.x - 24), sz.y - 24});
    ImGui::Begin("menu", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    ImGui::PushFont(font_, 30);
    ImGui::TextUnformatted("FRACTURE");
    ImGui::PopFont();
    ImGui::SameLine();
    ImGui::SetCursorPosY(ImGui::GetCursorPosY() + 13);
    ImGui::TextColored(kQuiet, "%s   The game is paused", FRACTURE_VERSION);
    ImGui::Dummy({0, 2});

    const std::pair<Page, const char*> pages[] = {{Page::Tools, "Tools"}, {Page::Spawn, "Spawn"}, {Page::Physics, "Physics"}, {Page::Graphics, "Graphics"}, {Page::World, "World"}, {Page::Controls, "Controls"}};
    const float tab = (ImGui::GetContentRegionAvail().x - 5 * 6) / 6;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {2, 9});
    for (int i = 0; i < 6; ++i) {
        if (i) ImGui::SameLine(0, 6);
        if (choice(pages[i].second, page_ == pages[i].first, {tab, 0})) page_ = pages[i].first;
    }
    ImGui::PopStyleVar();
    ImGui::Dummy({0, 2});
    ImGui::Separator();
    ImGui::BeginChild("page", {0, -192});
    const float full = ImGui::GetContentRegionAvail().x - kGutter;

    if (work_.active() && page_ != Page::Graphics && page_ != Page::Controls) {
        title("IN A CHALLENGE");
        ImGui::PushTextWrapPos(full);
        ImGui::Text("This is \"%s\". Tool power, spawning, gravity and travel belong to free play, and come back when it is over.", work_.challenge()->name);
        ImGui::PopTextWrapPos();
        ImGui::Dummy({0, 6});
        if (choice("Leave this challenge", false, {full, 0})) leaveChallenge();
    } else if (page_ == Page::Tools) {
        title("TOOL IN HAND");
        for (const ToolSet& set : toolSets()) {
            int i = 0;
            for (Tool t : set.tools) {
                if (i++ % 3) ImGui::SameLine(0, 8);
                if (choice(info(t).name, tool_ == t, {(full - 16) / 3, 0})) take(t);
            }
            ImGui::Dummy({0, 2});
        }
        ImGui::PushTextWrapPos(full);
        ImGui::TextColored(kQuiet, "%s", info(tool_).about);
        ImGui::PopTextWrapPos();
        title("POWER");
        slider("Hammer force", &breaker_->hammerForce, 0.25f, 5.0f, "%.2f x", Power::hammer);
        slider("Charge size", &breaker_->chargeSize, 0.5f, 8.0f, "%.1f kg", Power::charge);
        slider("Guns, rockets, bombs, boosters, winches", &arsenal_->power, 0.25f, 5.0f, "%.2f x", 1.0f);
        slider("How easily things break", &destruction_->energyScale, 0.25f, 4.0f, "%.2f x", 1.0f);
        slider("Wait between charges", &breaker_->fuseGap, 0.0f, 1.5f, "%.2f s", 0.09f);
        title("BUILDER");
        for (int i = 0; i < Builder::Count; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(Builder::kNames[i], builder_->piece == i, {(full - 24) / 4, 0})) { builder_->piece = i; tool_ = Tool::Build; }
        }
    } else if (page_ == Page::Spawn) {
        title("SHAPE");
        const auto items = spawnCatalogue();
        const float w = (full - 16) / 3;
        for (int i = 0; i < static_cast<int>(items.size()); ++i) {
            if (i % 3) ImGui::SameLine(0, 8);
            if (choice(items[static_cast<size_t>(i)].name, item_ == i, {w, 0})) item_ = i;
        }
        title("MATERIAL");
        const float w4 = (full - 24) / 4;
        for (int i = 0; i < kMaterialCount; ++i) {
            if (i % 4) ImGui::SameLine(0, 8);
            if (choice(material(static_cast<MaterialId>(i)).name, mat_ == i, {w4, 0})) mat_ = i;
        }
        title("SIZE");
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
        title("WORLD");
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
        title("OBJECT GRABBER");
        slider("Strength", &grabber_->strength, 1.0f, 100.0f, "%.1f x", 1.0f, ImGuiSliderFlags_Logarithmic);
        ImGui::TextColored(kQuiet, "Can lift about %s", mass(Grabber::kBaseForce * grabber_->strength / std::max(phys_.gravity, 0.5f)).c_str());
    } else if (page_ == Page::Graphics) {
        GraphicsSettings& g = user_.gfx;
        title("QUALITY");
        struct Preset { const char* name; int msaa, shadow; bool ao, fine; float scale; int debris; };
        const Preset ps[] = {{"Low", 1, 1024, false, false, 0.8f, 300}, {"Medium", 2, 1024, false, true, 1, 500}, {"High", 4, 2048, true, true, 1, 800}};
        const float w = (full - 16) / 3;
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, 8);
            const int ms = std::min(ps[i].msaa, renderer_->maxMsaa());
            const bool on = g.msaa == ms && g.shadowSize == ps[i].shadow && g.ambientOcclusion == ps[i].ao && g.fine == ps[i].fine && g.renderScale == ps[i].scale && user_.debris == ps[i].debris;
            if (choice(ps[i].name, on, {w, 0})) { g.msaa = ms; g.shadowSize = ps[i].shadow; g.ambientOcclusion = ps[i].ao; g.fine = ps[i].fine; g.renderScale = ps[i].scale; user_.debris = ps[i].debris; }
        }
        title("EDGE SMOOTHING");
        const std::pair<const char*, int> aa[] = {{"Basic", 1}, {"2x", 2}, {"4x", 4}};
        for (int i = 0; i < 3; ++i) {
            if (i) ImGui::SameLine(0, 8);
            ImGui::BeginDisabled(aa[i].second > renderer_->maxMsaa());
            ImGui::PushID(i);
            if (choice(aa[i].first, g.msaa == aa[i].second, {w, 0})) g.msaa = aa[i].second;
            ImGui::PopID();
            ImGui::EndDisabled();
        }
        title("SHADOW DETAIL");
        const std::pair<const char*, int> sh[] = {{"Standard", 1024}, {"Sharp", 2048}};
        for (int i = 0; i < 2; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(sh[i].first, g.shadowSize == sh[i].second, {(full - 8) / 2, 0})) g.shadowSize = sh[i].second;
        }
        ImGui::Dummy({0, 4});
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
        title("MAP");
        if (choice("Open the map   (M)", true, {full, 0})) { openMap(); ImGui::EndChild(); ImGui::End(); return; }
        ImGui::TextColored(kQuiet, "The whole world. Click a place on it to go there.");
        title("TIME OF DAY");
        char label[32];
        std::snprintf(label, sizeof label, "%02d:%02d", static_cast<int>(hour_), static_cast<int>((hour_ - std::floor(hour_)) * 60));
        ImGui::SetNextItemWidth(-kGutter);
        ImGui::SliderFloat("##hour", &hour_, 0, 23.99f, label, ImGuiSliderFlags_AlwaysClamp);
        const float w = (full - 24) / 4;
        const std::pair<const char*, float> times[] = {{"Dawn", 6.3f}, {"Morning", 9.4f}, {"Noon", 12.0f}, {"Evening", 17.6f}};
        for (int i = 0; i < 4; ++i) {
            if (i) ImGui::SameLine(0, 8);
            if (choice(times[i].first, std::abs(hour_ - times[i].second) < 0.02f, {w, 0})) hour_ = times[i].second;
        }
        ImGui::Checkbox("Day passes, one hour a minute", &dayCycle_);
        title("WEATHER");
        for (int k = 0; k < static_cast<int>(WeatherKind::Count); ++k) {
            if (k % 3) ImGui::SameLine(0, 8);
            if (choice(Weather::kNames[k], static_cast<int>(weather_->kind()) == k, {(full - 16) / 3, 0})) weather_->set(static_cast<WeatherKind>(k));
        }
        ImGui::Checkbox("Weather changes by itself", &weather_->changes);
        slider("Strength of the wind", &weather_->force, 0.0f, 5.0f, "%.1f x", 1.0f);
        title("DISASTERS");
        ImGui::BeginDisabled(work_.active());
        disasterButtons(full);
        ImGui::EndDisabled();
        slider("Strength of disasters", &disasters_->power, 0.3f, 3.0f, "%.1f x", 1.0f);
        title("GOLDEN GEARS");
        ImGui::PushTextWrapPos(full);
        ImGui::Text("%d of %d found", static_cast<int>(career_.found.size()), static_cast<int>(District::finds().size()));
        ImGui::TextColored(kQuiet, "Five are hidden in Harbor Bay, five in Green Valley, five in the city and the district. Look inside buildings, on board, high up and under water.");
        ImGui::PopTextWrapPos();
        title("BUILDINGS");
        const auto& sites = destruction_->sites();
        for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
            if (!sites[i].planned || sites[i].small) continue;
            ImGui::PushID(static_cast<int>(i));
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(sites[i].name.c_str());
            ImGui::SameLine(150);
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
        title("CONTROLS");
        const std::pair<const char*, const char*> keys[] = {
            {"W A S D", "Walk"}, {"Arrow keys", "Look around"}, {"Trackpad, mouse", "Look around"}, {"Shift", "Sprint"}, {"Ctrl or V", "Crouch, dive (tap Ctrl)"}, {"Space", "Jump"},
            {"C", "Camera: eyes, behind, front"}, {"E", "Pick up, drop, press a button, get in and out"}, {"Click or F", "Use the tool, throw"}, {"Two-finger click", "Same as E"}, {"Q", "Tools, objects, vehicles, recording, challenges"}, {"Scroll", "Next tool of the set, or distance"},
            {"1 to 6", "A set of tools. Again: the next one"}, {"R", "Set off charges, boosters, winches. Turn a piece"}, {"Hold R + look", "Rotate what you hold"}, {"Z", "Spawn"}, {"X", "Delete an object or a part"},
            {"While driving", "W A S D, Shift boost, Space brake, R upright"}, {"T", "Slow motion"}, {"Hold G", "Rebuild everything, or start the challenge again"}, {"H", "Show or hide FPS"}, {"M", "Map: click a place to go there"}, {"Tab or Esc", "Menu"}};
        for (const auto& [k, v] : keys) {
            ImGui::TextColored(kAccent, "%s", k);
            ImGui::SameLine(170);
            ImGui::TextUnformatted(v);
        }
        title("LOOKING AROUND");
        slider("Sensitivity", &user_.sensitivity, 0.1f, 4.0f, "%.2f x", 1.0f);
        ImGui::Checkbox("Invert up and down", &user_.invertY);
    }
    ImGui::EndChild();
    ImGui::Dummy({0, 2});
    float loud = user_.volume * 100;
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Sound");
    ImGui::SameLine(0, 12);
    ImGui::SetNextItemWidth(-96);
    if (ImGui::SliderFloat("##volume", &loud, 0, 100, user_.muted ? "off" : "%.0f %%", ImGuiSliderFlags_AlwaysClamp)) { user_.volume = loud / 100; user_.muted = false; }
    ImGui::SameLine(0, 8);
    if (choice(user_.muted ? "Turn on" : "Mute", user_.muted, {88, 0})) user_.muted = !user_.muted;
    if (choice("Challenges and awards", false, {ImGui::GetContentRegionAvail().x, 0})) openBoard(Board::List);
    const float half = (ImGui::GetContentRegionAvail().x - 8) / 2;
    if (choice("Continue", true, {half, 0})) setMenu(false);
    ImGui::SameLine(0, 8);
    if (choice(web::isFullscreen() ? "Leave full screen" : "Full screen", false, {half, 0})) web::fullscreen(!web::isFullscreen());
    if (choice(work_.active() ? "Leave the challenge, go to the home page" : "Exit free play, go to the home page", false, {ImGui::GetContentRegionAvail().x, 0})) goHome();
    ImGui::End();
}
} // namespace fr
