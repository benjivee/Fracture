#pragma once
// Colours and small building blocks shared by the parts of the interface.
#include <imgui.h>
#include <string>

namespace fr {
constexpr ImVec4 kInk(0.93f, 0.94f, 0.95f, 1), kQuiet(0.62f, 0.66f, 0.70f, 1), kPanel(0.055f, 0.065f, 0.078f, 0.94f), kLine(1, 1, 1, 0.09f),
    kAccent(1.00f, 0.47f, 0.10f, 1), kField(1, 1, 1, 0.065f), kFieldHot(1, 1, 1, 0.12f);
inline ImU32 col(ImVec4 c, float a = 1) { c.w *= a; return ImGui::ColorConvertFloat4ToU32(c); }

inline void centred(ImDrawList* d, ImFont* f, float size, ImVec2 at, ImU32 c, const std::string& s) {
    const ImVec2 t = f->CalcTextSizeA(size, 9999, 0, s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f + 1, at.y + 1}, IM_COL32(0, 0, 0, 150), s.c_str());
    d->AddText(f, size, {at.x - t.x * 0.5f, at.y}, c, s.c_str());
}
constexpr float kGutter = 12;   // space between a page and its scroll bar
inline bool choice(const char* label, bool on, ImVec2 size) {
    ImGui::PushStyleColor(ImGuiCol_Button, on ? kAccent : kField);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, on ? kAccent : kFieldHot);
    ImGui::PushStyleColor(ImGuiCol_Text, on ? ImVec4(0.08f, 0.05f, 0.03f, 1) : kInk);
    const bool hit = ImGui::Button(label, size);
    ImGui::PopStyleColor(3);
    return hit;
}
inline void title(const char* s) {
    ImGui::Dummy({0, 6});
    ImGui::TextColored(kQuiet, "%s", s);
}
} // namespace fr
