#include "font_ttf.h"
#include "game/app.h"
#include "platform/web.h"
#include <algorithm>
#include <cstdio>
#include <imgui.h>

namespace fr {
namespace {
constexpr ImVec4 kInk(0.93f, 0.94f, 0.95f, 1), kQuiet(0.62f, 0.66f, 0.70f, 1), kPanel(0.055f, 0.065f, 0.078f, 0.94f), kLine(1, 1, 1, 0.09f),
    kAccent(1.00f, 0.47f, 0.10f, 1), kField(1, 1, 1, 0.065f), kFieldHot(1, 1, 1, 0.12f);
ImU32 col(ImVec4 c, float a = 1) { c.w *= a; return ImGui::ColorConvertFloat4ToU32(c); }

std::string mass(float kg) {
    char b[48];
    if (kg >= 1000) std::snprintf(b, sizeof b, "%.2f t", kg / 1000);
    else if (kg >= 10) std::snprintf(b, sizeof b, "%.0f kg", kg);
    else std::snprintf(b, sizeof b, "%.1f kg", kg);
    return b;
}
void centred(ImDrawList* d, ImFont* f, float size, ImVec2 at, ImU32 c, const std::string& s) {
    const ImVec2 t = f->CalcTextSizeA(size, 9999, 0, s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f + 1, at.y + 1}, IM_COL32(0, 0, 0, 150), s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f, at.y}, c, s.c_str());
}
constexpr float kGutter = 12;   // space between a page and its scroll bar
bool choice(const char* label, bool on, ImVec2 size) {
    ImGui::PushStyleColor(ImGuiCol_Button, on ? kAccent : kField);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? kAccent : kFieldHot);
    ImGui::PushStyleColor(ImGuiCol_Text, on ? ImVec4(0.08f, 0.05f, 0.03f, 1) : kInk);
    const bool hit = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return hit;
}
void title(const char* s) {
    ImGui::Dummy({0, 6});
    ImGui::TextColored(kQuiet, "%s", s);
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

void App::drawHud(float) {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize, mid(sz.x * 0.5f, sz.y * 0.5f);
    const float line = 17;

    if (!menu_) {
        const ObjectId held = grabber_->held();
        const auto look = held == kNoObject ? grabber_->look(aim(alpha_)) : std::nullopt;
        const bool hot = look.has_value();
        if (held == kNoObject) {
            d->AddCircleFilled(mid, hot ? 4.0f : 2.6f, col({0, 0, 0, 1}, 0.45f), 20);
            d->AddCircleFilled(mid, hot ? 3.0f : 1.7f, hot ? col(kAccent) : col(kInk, 0.95f), 20);
            if (hot) d->AddCircle(mid, 11, col(kAccent, 0.9f), 32, 1.6f);
        }
        const Object* o = physics_->get(hot ? look->object : held);
        if (o) {
            const std::string name = objectName(o->desc);
            const float y = held == kNoObject ? mid.y + 24 : sz.y - 132;
            const bool hands = tool_ == Tool::Hands;
            const char* hint = held == kNoObject ? hands ? "E or F  pick up" : "E  pick up" : grabber_->straining() ? "Too heavy to lift cleanly   |   E  drop" : "F  throw   |   Hold R  rotate   |   [ ]  distance   |   E  drop";
            const float wide = std::max(font_->CalcTextSizeA(19, FLT_MAX, 0, (name + "   " + mass(o->mass)).c_str()).x, font_->CalcTextSizeA(15, FLT_MAX, 0, hint).x) * 0.5f + 14;
            d->AddRectFilled({mid.x - wide, y - 7}, {mid.x + wide, y + 47}, col({0.03f, 0.035f, 0.04f, 1}, 0.62f), 7);
            centred(d, font_, 19, {mid.x, y}, col(kInk), name + "   " + mass(o->mass));
            centred(d, font_, 15, {mid.x, y + 24}, held != kNoObject && grabber_->straining() ? col(kAccent) : col(kQuiet), hint);
        }
        const ObjectDesc preview = describe(item_, static_cast<MaterialId>(mat_), scale_);
        const std::string sel = objectName(preview);
        const std::string info = mass(material(preview.mat).density * shapeVolume(preview.shape, preview.size) * preview.fill);
        const ImVec2 a(24, sz.y - 88), b(290, sz.y - 24);
        d->AddRectFilled(a, b, col(kPanel, 0.80f), 8);
        d->AddRectFilled({a.x, a.y + 10}, {a.x + 3, b.y - 10}, col(kAccent), 2);
        d->AddText(font_, 18, {a.x + 18, a.y + 11}, col(kInk), sel.c_str());
        d->AddText(font_, 14, {a.x + 18, a.y + 36}, col(kQuiet), ("Q  spawn   |   " + info).c_str());
        // What the use key does now.
        const std::string charges = "F  place   |   B  blow up (" + std::to_string(breaker_->charges().size()) + " placed)";
        const char* uses[] = {"F  pick up, throw", "F  swing", charges.c_str(), "Hold F  cut through"};
        const ImVec2 ta(24, a.y - 74), tb(290, a.y - 10);
        d->AddRectFilled(ta, tb, col(kPanel, 0.80f), 8);
        d->AddRectFilled({ta.x, ta.y + 10}, {ta.x + 3, tb.y - 10}, col(kInk, 0.8f), 2);
        d->AddText(font_, 18, {ta.x + 18, ta.y + 11}, col(kInk), kToolNames[static_cast<int>(tool_)]);
        d->AddText(font_, 14, {ta.x + 200, ta.y + 14}, col(kQuiet), "Z  next");
        d->AddText(font_, 14, {ta.x + 18, ta.y + 36}, col(kQuiet), uses[static_cast<int>(tool_)]);
        if (tool_ == Tool::Cutter && breaker_->cutting() > 0) {
            d->PathArcTo(mid, 16, -1.5708f, -1.5708f + 6.2832f * breaker_->cutting(), 32);
            d->PathStroke(col(kAccent), 4.0f);
        }
        const char* keys = "M  menu     V  camera     G  reset     T  slow motion";
        const ImVec2 ks = font_->CalcTextSizeA(14, 9999, 0, keys);
        d->AddRectFilled({sz.x - ks.x - 52, sz.y - 54}, {sz.x - 24, sz.y - 24}, col(kPanel, 0.62f), 7);
        d->AddText(font_, 14, {sz.x - ks.x - 38, sz.y - 47}, col(kInk, 0.85f), keys);
        if (slow_) centred(d, font_, 16, {mid.x, 24}, col(kAccent), "SLOW MOTION");
    }
    if (user_.showStats) {
        char b[240];
        const FrameStats st = renderer_->stats();
        std::snprintf(b, sizeof b, "%.0f FPS\n%.1f ms slowest frame\n%.2f ms physics\n%d moving, %d spawned\n%d of %d drawn\nBuilding: %d parts stand, %d%% of strength used", static_cast<double>(fps_), static_cast<double>(worst_),
                      static_cast<double>(physMs_), physics_->movingCount(), physics_->spawnedCount(), st.drawn, st.total,
                      std::max(0, destruction_->standing() - 1), std::min(999, static_cast<int>(destruction_->worstLoad() * 100)));
        const ImVec2 t = font_->CalcTextSizeA(14, 9999, 0, b);
        d->AddRectFilled({sz.x - t.x - 48, 20}, {sz.x - 20, 34 + t.y}, col(kPanel, 0.62f), 7);
        d->AddText(font_, 14, {sz.x - t.x - 34, 27}, col(kInk, 0.92f), b);
    }
    if (messageTime_ > 0 && !message_.empty()) centred(d, font_, line, {mid.x, sz.y * 0.80f}, col(kInk, std::min(1.0f, messageTime_ * 2)), message_);
}

void App::drawMenu() {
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
    ImGui::TextColored(kQuiet, "%s  Stage 2 test yard", FRACTURE_VERSION);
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
    ImGui::BeginChild("page", {0, -64});
    const float full = ImGui::GetContentRegionAvail().x - kGutter;

    if (page_ == Page::Tools) {
        title("TOOL IN HAND");
        for (int i = 0; i < static_cast<int>(Tool::Count); ++i) {
            if (i % 2) ImGui::SameLine(0, 8);
            if (choice(kToolNames[i], tool_ == static_cast<Tool>(i), {(full - 8) / 2, 0})) tool_ = static_cast<Tool>(i);
        }
        const char* about[] = {"Picks up and throws loose objects. E does this with any tool.",
                               "Cracks and breaks what you hit. Three blows go through a concrete column.",
                               "Sticks where you point. Place up to 12, stand back, then press B.",
                               "Hold it on a part. Steel comes off at its nearest joint, everything else is cut through."};
        ImGui::PushTextWrapPos(full);
        ImGui::TextColored(kQuiet, "%s", about[static_cast<int>(tool_)]);
        ImGui::PopTextWrapPos();
        title("POWER");
        slider("Hammer force", &breaker_->hammerForce, 0.25f, 5.0f, "%.2f x", 1.0f);
        slider("Charge size", &breaker_->chargeSize, 0.5f, 8.0f, "%.1f kg", 2.0f);
        slider("How easily things break", &destruction_->energyScale, 0.25f, 4.0f, "%.2f x", 1.0f);
        title("BUILDING");
        ImGui::Text("%d of 240 parts standing", std::max(0, destruction_->standing() - 1));
        ImGui::PushTextWrapPos(full);
        ImGui::TextColored(kQuiet, "The hardest working joint uses %d%% of its strength. At 100%% it gives way.", std::min(999, static_cast<int>(destruction_->worstLoad() * 100)));
        ImGui::PopTextWrapPos();
        ImGui::Dummy({0, 4});
        if (choice("Rebuild everything", false, {full, 0})) reset();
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
        title("ENVIRONMENT");
        if (choice("Reset the yard", false, {full, 0})) reset();
        ImGui::TextColored(kQuiet, "Puts every object back and removes what you spawned.");
    } else {
        title("CONTROLS");
        const std::pair<const char*, const char*> keys[] = {
            {"W A S D", "Walk"}, {"Arrow keys", "Look around"}, {"Trackpad, mouse", "Look around"}, {"Shift", "Sprint"}, {"C", "Crouch"}, {"Space", "Jump"},
            {"V", "First or third person"}, {"E", "Pick up, drop"}, {"Z", "Next tool"}, {"F or click", "Use the tool, throw"}, {"B", "Set off the charges"}, {"Hold R + look", "Rotate what you hold"},
            {"[ ] or scroll", "Distance, or choose shape"}, {"1 to 8", "Choose material"}, {"Q", "Spawn"}, {"X", "Delete object"},
            {"T", "Slow motion"}, {"G", "Reset the yard"}, {"H", "Show or hide FPS"}, {"M, Tab or Esc", "Menu"}};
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
    const float half = (ImGui::GetContentRegionAvail().x - 8) / 2;
    if (choice("Continue", true, {half, 0})) setMenu(false);
    ImGui::SameLine(0, 8);
    if (choice(web::isFullscreen() ? "Leave full screen" : "Full screen", false, {half, 0})) web::fullscreen(!web::isFullscreen());
    ImGui::End();
}
} // namespace fr
