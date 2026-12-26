#pragma once
// Colours and small building blocks shared by the parts of the interface, so that every screen looks and behaves the same.
#include "game/icons.h"
#include "game/outlines.h"
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <imgui.h>
#include <map>
#include <string>

namespace fr {
constexpr ImVec4 kInk(0.93f, 0.94f, 0.95f, 1), kQuiet(0.60f, 0.65f, 0.70f, 1), kPanel(0.052f, 0.063f, 0.078f, 0.96f), kLine(1, 1, 1, 0.08f), kRail(0.035f, 0.043f, 0.055f, 1),
    kAccent(1.00f, 0.47f, 0.10f, 1), kField(1, 1, 1, 0.055f), kFieldHot(1, 1, 1, 0.12f), kOnAccent(0.08f, 0.05f, 0.03f, 1);
inline ImU32 col(ImVec4 c, float a = 1) { c.w *= a; return ImGui::ColorConvertFloat4ToU32(c); }

inline std::string clockTime(float s) { char b[16]; std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(s) / 60, static_cast<int>(s) % 60); return b; }

inline void centred(ImDrawList* d, ImFont* f, float size, ImVec2 at, ImU32 c, const std::string& s) {
    const ImVec2 t = f->CalcTextSizeA(size, 9999, 0, s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f + 1, at.y + 1}, IM_COL32(0, 0, 0, 150), s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f, at.y}, c, s.c_str());
}
// A picture from game/icons.h, with its middle at a spot.
inline void picto(ImDrawList* d, const char* picture, ImVec2 mid, float size, ImU32 c) {
    ImFont* f = ImGui::GetFont();
    const ImVec2 t = f->CalcTextSizeA(size, 9999, 0, picture);
    d->AddText(f, size, {mid.x - t.x * 0.5f, mid.y - t.y * 0.5f + size * 0.21f}, c, picture);
}

// Where every button of the open screen is, for the browser tests.
inline std::map<std::string, ImVec2>& spots() { static std::map<std::string, ImVec2> s; return s; }

// A building on a map. `corner`: the world at the left top of the screen; `scale`: pixels a metre.
void drawOutline(ImDrawList* d, const Outline& o, glm::vec2 corner, float scale, ImU32 fill, ImU32 line, float wide);

constexpr float kGutter = 14;   // space between a page and its scroll bar

// Every button there is: a picture (or null), a word, chosen or not.
struct Look { bool on = false, left = false, bare = false, big = false; ImVec4 tone = kAccent; };
inline bool button(const char* picture, const char* label, ImVec2 size, Look k = {}) {
    const ImGuiStyle& style = ImGui::GetStyle();
    const char* end = std::strstr(label, "##");                 // what follows is only its identity
    const std::string word(label, end ? static_cast<size_t>(end - label) : std::strlen(label));
    ImFont* f = ImGui::GetFont();
    const float line = ImGui::GetFontSize() * (k.big ? 1.12f : 1.0f);
    float w = f->CalcTextSizeA(line, 9999, 0, word.c_str()).x;
    const float pic = picture ? line * 1.18f : 0, gap = picture && !word.empty() ? 10.0f : 0;
    if (size.x <= 0) size.x = size.x < 0 ? ImGui::GetContentRegionAvail().x + size.x : w + pic + gap + 2 * style.FramePadding.x;
    if (size.y <= 0) size.y = line + 2 * style.FramePadding.y;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    ImGui::PushID(picture ? picture : "");
    const bool hit = ImGui::InvisibleButton(label, {std::max(size.x, 1.0f), std::max(size.y, 1.0f)}, ImGuiButtonFlags_EnableNav);
    ImGui::PopID();
    const bool hot = ImGui::IsItemHovered(), down = ImGui::IsItemActive(), off = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled;
    if (ImGui::IsItemVisible()) spots()[word.empty() ? (end ? end + 2 : label) : word] = {a.x + size.x * 0.5f, a.y + size.y * 0.5f};
    ImDrawList* d = ImGui::GetWindowDrawList();
    const ImVec2 b(a.x + size.x, a.y + size.y);
    const float fade = off ? 0.38f : 1.0f, round = 8;
    if (k.on) d->AddRectFilled(a, b, col(k.tone, fade * (down ? 0.85f : 1)), round);
    else if (!k.bare || hot) d->AddRectFilled(a, b, col(hot && !off ? kFieldHot : kField, down ? 1.4f : 1), round);
    if (!k.on && !k.bare) d->AddRect(a, b, col(kInk, hot && !off ? 0.22f : 0.07f), round);
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) d->AddRect({a.x - 2, a.y - 2}, {b.x + 2, b.y + 2}, col(kInk, 0.9f), round + 2, 2.0f);
    const ImU32 ink = k.on ? col(kOnAccent, off ? 0.6f : 1) : col(kInk, fade);
    const float room = size.x - pic - gap - (k.left ? 26.0f : 8.0f);
    const float fit = w > room && room > 10 ? std::max(0.72f, room / w) : 1;                     // a long word gets a little smaller instead of being cut
    w *= fit;
    float x = k.left ? a.x + 14 : a.x + (size.x - w - pic - gap) * 0.5f;
    const float mid = a.y + size.y * 0.5f;
    if (picture) { picto(d, picture, {x + pic * 0.5f, mid}, pic, k.on ? ink : col(k.tone.x == kAccent.x ? (hot ? kInk : kQuiet) : k.tone, fade)); x += pic + gap; }
    d->AddText(f, line * fit, {x, mid - line * fit * 0.5f}, ink, word.c_str());
    if (hot && !off) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return hit;
}
inline bool choice(const char* label, bool on, ImVec2 size, const char* picture = nullptr) { return button(picture, label, size, {.on = on}); }
inline void title(const char* s) {
    ImGui::Dummy({0, 8});
    ImGui::PushFont(nullptr, 14);
    ImGui::TextColored(kQuiet, "%s", s);
    ImGui::PopFont();
}
// A larger button that also says what it does.
inline bool card(const char* picture, const char* label, const char* about, ImVec2 size, bool on = false, ImVec4 tone = kAccent) {
    const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + size.x, a.y + size.y);
    ImGui::PushID(picture);
    const bool hit = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    ImGui::PopID();
    const bool off = ImGui::GetItemFlags() & ImGuiItemFlags_Disabled, hot = ImGui::IsItemHovered() && !off;
    if (ImGui::IsItemVisible()) spots()[label] = {a.x + size.x * 0.5f, a.y + size.y * 0.5f};
    ImDrawList* d = ImGui::GetWindowDrawList();
    const float fade = off ? 0.38f : 1.0f;
    d->AddRectFilled(a, b, col(hot ? kFieldHot : kField, ImGui::IsItemActive() ? 1.4f : 1), 10);
    d->AddRect(a, b, on || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible) ? col(tone) : col(kInk, hot ? 0.24f : 0.07f), 10, on ? 2.0f : 1.0f);
    const float box = std::min(44.0f, size.y - 20);
    const ImVec2 p(a.x + 12, a.y + (size.y - box) * 0.5f);
    d->AddRectFilled(p, {p.x + box, p.y + box}, col(tone, (hot ? 0.30f : 0.18f) * fade), 9);
    picto(d, picture, {p.x + box * 0.5f, p.y + box * 0.5f}, box * 0.58f, col(tone, fade));
    const float x = p.x + box + 12, w = b.x - x - 10;
    ImFont* f = ImGui::GetFont();
    const bool words = about && *about;
    const float tall = words ? f->CalcTextSizeA(13.5f, 9999, w, about).y : 0, y = a.y + (size.y - 19 - (words ? tall + 3 : 0)) * 0.5f;
    d->PushClipRect(a, b, true);
    d->AddText(f, 17, {x, y}, col(kInk, fade), label);
    if (words) d->AddText(f, 13.5f, {x, y + 22}, col(kQuiet, fade), about, nullptr, w);
    d->PopClipRect();
    if (hot) ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
    return hit;
}
// A screen in the middle of the window: a dark world behind, no frame of its own.
inline void openScreen(const char* id, ImVec2 size, float shade = 0.62f) {
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, sz, IM_COL32(4, 6, 9, static_cast<int>(shade * 255)));
    ImGui::SetNextWindowPos({sz.x * 0.5f, sz.y * 0.5f}, 0, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(size.x, sz.x - 20), std::min(size.y, sz.y - 20)});
    ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
}
inline void headline(const char* text, float size = 26) { ImGui::PushFont(nullptr, size); ImGui::TextUnformatted(text); ImGui::PopFont(); }
} // namespace fr
