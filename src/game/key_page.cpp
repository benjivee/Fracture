// The Controls page of the menu: every key, and a way to change it. What the keys mean is in keys.cpp.
#include "game/app.h"
#include "game/icons.h"
#include "game/keys.h"
#include "game/look.h"
#include "platform/web.h"

namespace fr {
// While the page waits for a key, everything pressed comes here and does nothing else.
bool App::chooseKey(const std::string& pressed) {
    if (choosing_ < 0 || page_ != Page::Controls || quick_ || map_ || board_ != Board::None) return false;
    const std::string code = keys::plain(pressed);
    wanted_.clear();
    trouble_.clear();
    if (code == "Escape" || code == keys::bound(choosing_)) { choosing_ = -1; return true; }
    if (const char* why = keys::refuse(code)) { trouble_ = keys::name(code) + " " + why + ". Press another key."; return true; }
    if (keys::user(code) >= 0) { wanted_ = code; return true; }                                  // the page asks whether to swap
    keys::bind(choosing_, code);
    keepKeys();
    return true;
}
void App::keepKeys() {
    choosing_ = -1;
    wanted_.clear();
    trouble_.clear();
    if (!web::store("fracture-keys", keys::save())) say("The browser refuses to remember your keys. They last until you close the page");
    web::keysChanged(keys::walking(), keys::labels());
}

void App::drawKeys(float full) {
    ImGui::PushTextWrapPos(full);
    ImGui::TextColored(kQuiet, "Click a key, then press the one you want instead. Your keys are remembered in this browser.");
    ImGui::PopTextWrapPos();
    ImGui::Dummy({0, 2});
    ImGui::BeginDisabled(!keys::changed());
    if (button(icon::kRotateCcw, "Restore the usual keys", {full, 38})) { keys::reset(); keepKeys(); say("The usual keys are back"); }
    ImGui::EndDisabled();

    ImDrawList* l = ImGui::GetWindowDrawList();
    const float wide = 130;
    const auto& all = keys::actions();
    for (int i = 0; i < static_cast<int>(all.size()); ++i) {
        const keys::Action& a = all[static_cast<size_t>(i)];
        if (a.group) title(a.group);
        const bool on = choosing_ == i, own = keys::bound(i) != a.code;
        const ImVec2 p = ImGui::GetCursorScreenPos();
        l->AddText({p.x, p.y + 7}, col(on || own ? kInk : kQuiet), a.about);
        ImGui::SetCursorPosX(ImGui::GetCursorPosX() + full - wide);
        ImGui::PushID(i);
        if (choice(on ? "Press a key" : keys::name(keys::bound(i)).c_str(), on, {wide, 32})) { choosing_ = on ? -1 : i; wanted_.clear(); trouble_.clear(); }
        if (on && !trouble_.empty()) ImGui::TextColored(kAccent, "%s", trouble_.c_str());
        if (on && !wanted_.empty()) {
            const int other = keys::user(wanted_);
            ImGui::PushTextWrapPos(full);
            ImGui::TextColored(kAccent, "%s is already used for: %s", keys::name(wanted_).c_str(), all[static_cast<size_t>(other)].about);
            ImGui::PopTextWrapPos();
            const std::string swap = "Swap them: the other one gets " + keys::name(keys::bound(i));
            if (choice(swap.c_str(), true, {(full - 8) * 0.6f, 36})) { keys::bind(i, wanted_); keepKeys(); }
            ImGui::SameLine(0, 8);
            if (choice("Leave it as it was", false, {(full - 8) * 0.4f, 36})) { choosing_ = -1; wanted_.clear(); }
        }
        ImGui::PopID();
    }
    title("Always the same");
    static constexpr std::pair<const char*, const char*> fixed[] = {{"Trackpad, mouse", "Look around"}, {"Click", "Use the tool, throw"}, {"Two-finger click", "Pick up, get in"}, {"Scroll", "Next tool, or how far away you hold something"},
                                                                    {"1 to 6", "A set of tools. Again: the next one"}, {"Tab or Esc", "Menu"}};
    for (const auto& [k, v] : fixed) {
        const ImVec2 p = ImGui::GetCursorScreenPos(), t = ImGui::CalcTextSize(k);
        l->AddText({p.x, p.y + 4}, col(kQuiet), v);
        l->AddRectFilled({p.x + full - t.x - 16, p.y}, {p.x + full, p.y + 26}, col(kInk, 0.07f), 6);
        l->AddText({p.x + full - t.x - 8, p.y + 4}, col(kInk, 0.8f), k);
        ImGui::Dummy({full, 26});
    }
}
}
