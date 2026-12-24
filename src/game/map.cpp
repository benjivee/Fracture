// The map of the whole world, on M: what stands and what has fallen, where you are, and the way to travel.
#include "game/app.h"
#include "game/look.h"
#include <cstdio>

namespace fr {
namespace {
constexpr float kMaxZoom = 6;
constexpr ImVec4 kRoom(0.42f, 0.78f, 1.0f, 1), kSea(0.07f, 0.25f, 0.33f, 1);
ImVec4 vec(glm::vec3 c) { return {c.x, c.y, c.z, 1}; }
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
    setMenu(false);
    if (beside && *p.name) say(std::string(p.name) + (p.indoors ? " is gone or blocked. This is the ground beside it" : " is blocked. This is beside it"));
    else if (*p.name) say(p.name);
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
    d->AddRectFilled({0, 0}, sz, IM_COL32(9, 12, 15, 250));

    // Where the world goes: right of the column with the words, or under them in a narrow window.
    const bool narrow = sz.x < 760;
    const glm::vec2 a(narrow ? 0 : 280, narrow ? 150 : 0), room(sz.x - a.x, sz.y - a.y), world = District::kHi - District::kLo;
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
    constexpr float kApart = 15;
    for (int round = 0; round < 12; ++round) for (size_t i = 0; i < pins.size(); ++i) for (size_t j = i + 1; j < pins.size(); ++j) {
        glm::vec2 gap = pins[j] - pins[i];
        const float far = glm::length(gap);
        if (far >= kApart) continue;
        gap = far > 0.1f ? gap / far : glm::vec2(std::cos(static_cast<float>(j)), std::sin(static_cast<float>(j)));
        pins[i] -= gap * (kApart - far) * 0.5f;
        pins[j] += gap * (kApart - far) * 0.5f;
    }
    mapPins_ = pins;

    d->PushClipRect({a.x, a.y}, sz, true);
    for (const auto& r : District::areas()) d->AddRectFilled(at(r.lo), at(r.hi), col(vec(r.tint)));
    for (const auto& r : district_->pools()) d->AddRectFilled(at(r.lo), at(r.hi), col(kSea));
    for (const auto& r : district_->roads()) d->AddRectFilled(at(r.lo), at(r.hi), IM_COL32(96, 102, 110, 255));
    const glm::vec2 point = glm::vec2(mouse.x, mouse.y) / scale + corner;
    int under = -1;                                          // the building under the pointer
    for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) {
        const auto& s = sites[i];
        if (!s.planned) continue;
        const float left = static_cast<float>(whole_[i]) / static_cast<float>(s.planned);
        ImVec2 p = at(s.lo), q = at(s.hi);
        if (s.small && std::max(s.hi.x - s.lo.x, s.hi.y - s.lo.y) > 9) continue;               // cars or lamps all over the town count as one
        if (s.small) { d->AddRectFilled(p, {std::max(q.x, p.x + 1.5f), std::max(q.y, p.y + 1.5f)}, IM_COL32(150, 156, 160, left > 0.5f ? 130 : 50)); continue; }
        d->AddRectFilled({p.x + 2, p.y + 2}, {q.x + 2, q.y + 2}, IM_COL32(0, 0, 0, 90), 2);
        d->AddRectFilled(p, q, left > 0.985f ? IM_COL32(138, 149, 160, 255) : left > 0.5f ? IM_COL32(240, 165, 60, 255) : IM_COL32(200, 62, 40, 255), 2);
        if (over && !mapKeyed_ && point.x > s.lo.x && point.x < s.hi.x && point.y > s.lo.y && point.y < s.hi.y) under = static_cast<int>(i);
        if (work_.active() && (work_.target(i) || work_.guarded(i))) d->AddRect({p.x - 4, p.y - 4}, {q.x + 4, q.y + 4}, work_.target(i) ? IM_COL32(255, 80, 50, 255) : IM_COL32(90, 190, 255, 255), 2, 0, 2.4f);
    }
    if (under >= 0) d->AddRect(at(sites[static_cast<size_t>(under)].lo), at(sites[static_cast<size_t>(under)].hi), col(kInk), 2.0f, 0, 2.0f);

    // The pointer chooses when it moves, and the keys when they are pressed.
    const glm::vec2 now(mouse.x, mouse.y);
    if (over && !dragging && (now != mapMouse_ || click)) {
        mapPick_ = -1;
        mapKeyed_ = false;
        float best = 11;
        for (size_t i = 0; i < pins.size(); ++i) if (const float far = glm::distance(pins[i], now); far < best) { best = far; mapPick_ = static_cast<int>(i); }
        if (mapPick_ < 0 && under >= 0)
            for (size_t i = 0; i < places.size(); ++i) if (sites[static_cast<size_t>(under)].name == places[i].name) mapPick_ = static_cast<int>(i);
    }
    mapMouse_ = now;

    // Names, as many as fit. The regions first, then the chosen place, then the rest.
    std::vector<glm::vec4> taken;
    auto write = [&](glm::vec2 mid, float size, ImU32 c, const std::string& text, bool always) {
        const ImVec2 t = font_->CalcTextSizeA(size, 9999, 0, text.c_str());
        const glm::vec4 box(mid.x - t.x * 0.5f - 3, mid.y - 1, mid.x + t.x * 0.5f + 3, mid.y + t.y + 1);
        if (!always && std::any_of(taken.begin(), taken.end(), [&](const glm::vec4& b) { return box.x < b.z && box.z > b.x && box.y < b.w && box.w > b.y; })) return false;
        if (always) d->AddRectFilled({box.x - 3, box.y - 1}, {box.z + 3, box.w + 1}, IM_COL32(9, 12, 15, 235), 4);
        centred(d, font_, size, {mid.x, mid.y}, c, text);
        taken.push_back(box);
        return true;
    };
    for (const auto& p : pins) taken.push_back({p.x - 6, p.y - 6, p.x + 6, p.y + 6});
    if (mapPick_ >= 0) {
        const ImVec2 t = font_->CalcTextSizeA(16, 9999, 0, places[static_cast<size_t>(mapPick_)].name);
        const glm::vec2 p = pins[static_cast<size_t>(mapPick_)];
        taken.push_back({p.x - t.x * 0.5f - 6, p.y + 8, p.x + t.x * 0.5f + 6, p.y + 30});
    }
    for (const auto& r : District::areas()) {
        const ImVec2 p = at({(r.lo.x + r.hi.x) * 0.5f, r.lo.y});
        const float y = std::string_view(r.name) == "Metro City" ? -1.0f : r.lo.y == District::kLo.y ? 8.0f : -24.0f;      // above the city there is no room but on its edge
        if (std::string_view(r.name) == "Harbor Bay") { const ImVec2 sea = at({219, 215}); write({sea.x, sea.y}, 20, IM_COL32(255, 255, 255, 150), "HARBOR BAY", false); continue; }
        std::string big(r.name);
        for (char& c : big) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
        if (std::string_view(r.name) == "Metro City") { const ImVec2 c = at({397, -80}); write({c.x, c.y - 26}, 20, IM_COL32(255, 255, 255, 150), big, false); continue; }
        write({p.x, p.y + y}, std::string_view(r.name) == "Industrial District" ? 15.0f : 20.0f, IM_COL32(255, 255, 255, 150), big, false);
    }
    for (size_t i = 0; i < places.size(); ++i) {
        const ImVec4 c = places[i].indoors ? kRoom : kAccent;
        const ImVec2 p(pins[i].x, pins[i].y);
        d->AddCircleFilled(p, 6.5f, IM_COL32(9, 12, 15, 255));
        d->AddCircleFilled(p, 4.8f, col(c));
        if (static_cast<int>(i) == mapPick_) continue;
        const float w = font_->CalcTextSizeA(13, 9999, 0, places[i].name).x * 0.5f + 13;
        for (glm::vec2 off : {glm::vec2(0, 8), {0, -23}, {w, -8}, {-w, -8}}) if (write(pins[i] + off, 13, col(kInk, 0.92f), places[i].name, false)) break;
    }
    if (mapZoom_ > 1.7f) for (const auto& s : sites) {       // the other buildings, once there is room for their names
        if (!s.planned || s.small || std::any_of(places.begin(), places.end(), [&](const auto& p) { return s.name == p.name; })) continue;
        const ImVec2 p = at((s.lo + s.hi) * 0.5f);
        write({p.x, p.y - 8}, 13, col(kInk, 0.75f), s.name, false);
    }
    const glm::vec3 feet = player_->feet(1), v = glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0)) * glm::vec3(0, 0, -1);
    const ImVec2 me = at({feet.x, feet.z});
    auto arrow = [&](float s, ImU32 c) { d->AddTriangleFilled({me.x + v.x * 12 * s, me.y + v.z * 12 * s}, {me.x - (v.x * 7 + v.z * 8) * s, me.y - (v.z * 7 - v.x * 8) * s}, {me.x - (v.x * 7 - v.z * 8) * s, me.y - (v.z * 7 + v.x * 8) * s}, c); };
    arrow(1.45f, IM_COL32(9, 12, 15, 255));
    arrow(1.0f, IM_COL32(120, 255, 140, 255));
    if (mapPick_ >= 0) {
        const glm::vec2 p = pins[static_cast<size_t>(mapPick_)];
        d->AddCircle({p.x, p.y}, 10, col(kInk), 0, 2.5f);
        write({p.x, p.y + 12}, 16, col(kInk), places[static_cast<size_t>(mapPick_)].name, true);
    } else if (under >= 0) {
        write({now.x, now.y + 20}, 16, col(kInk), sites[static_cast<size_t>(under)].name, true);
    }
    d->PopClipRect();

    // The column with the words.
    const float w = narrow ? sz.x - 32 : 240;
    d->AddRectFilled({0, 0}, narrow ? ImVec2(sz.x, a.y) : ImVec2(a.x, sz.y), col(kPanel, 1));
    ImGui::SetCursorPos({16, 14});
    ImGui::BeginChild("words", {w + 8, narrow ? a.y - 16 : sz.y - 24}, 0, ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground);
    ImGui::PushFont(font_, 26);
    ImGui::TextUnformatted("MAP");
    ImGui::PopFont();
    ImGui::PushTextWrapPos(w);
    if (work_.active()) ImGui::TextColored(kAccent, "On a job you get about on foot or by car. Travelling by map belongs to free play.");
    else ImGui::TextUnformatted("Click a dot, a building or any spot to go there.");
    if (!narrow) ImGui::Dummy({0, 8});
    const District::Place* chosen = mapPick_ >= 0 ? &places[static_cast<size_t>(mapPick_)] : nullptr;
    int shown = under;
    if (chosen) { shown = -1; for (size_t i = 0; i < sites.size() && i < whole_.size(); ++i) if (sites[i].planned && !sites[i].small && sites[i].name == chosen->name) shown = static_cast<int>(i); }
    if (!narrow) {
        ImGui::BeginChild("chosen", {w, 96}, 0, ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoBackground);
        ImGui::PushTextWrapPos(w);
        const glm::vec3 spot = chosen ? chosen->at : glm::vec3(point.x, 0, point.y);
        if (chosen || shown >= 0) {
            ImGui::PushFont(font_, 21);
            ImGui::TextColored(chosen && chosen->indoors ? kRoom : kAccent, "%s", chosen ? chosen->name : sites[static_cast<size_t>(shown)].name.c_str());
            ImGui::PopFont();
            ImGui::TextColored(kQuiet, "%s%s", District::regionAt(spot), chosen && chosen->indoors ? ", indoors" : "");
            if (shown >= 0) ImGui::TextColored(kQuiet, "%d of %d parts whole", whole_[static_cast<size_t>(shown)], sites[static_cast<size_t>(shown)].planned);
        } else {
            ImGui::TextColored(kQuiet, "You are in %s.\nThe game is paused.", District::regionAt(feet));
        }
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
    }
    if (choice("+", false, {52, 34})) mapZoom_ = std::min(kMaxZoom, mapZoom_ * 1.4f);
    ImGui::SameLine(0, 8);
    if (choice("-", false, {52, 34})) mapZoom_ = std::max(1.0f, mapZoom_ / 1.4f);
    ImGui::SameLine(0, 8);
    if (choice("All", false, {52, 34})) mapZoom_ = 1;
    ImGui::SameLine(0, 8);
    const bool shut = choice("Close", false, {60, 34});
    if (!narrow) {
        ImGui::Dummy({0, 10});
        auto key = [&](ImU32 c, bool round, const char* text) {
            const ImVec2 p = ImGui::GetCursorScreenPos();
            ImDrawList* l = ImGui::GetWindowDrawList();
            if (round) l->AddCircleFilled({p.x + 8, p.y + 10}, 5, c); else l->AddRectFilled({p.x + 2, p.y + 4}, {p.x + 14, p.y + 16}, c, 2);
            ImGui::SetCursorPosX(26);
            ImGui::TextColored(kQuiet, "%s", text);
        };
        key(IM_COL32(120, 255, 140, 255), true, "You");
        key(col(kAccent), true, "Place");
        key(col(kRoom), true, "Place indoors");
        key(IM_COL32(138, 149, 160, 255), false, "Building, whole");
        key(IM_COL32(240, 165, 60, 255), false, "Building, damaged");
        key(IM_COL32(200, 62, 40, 255), false, "Building, mostly gone");
        ImGui::Dummy({0, 10});
        ImGui::TextColored(kQuiet, "Scroll, + and -   zoom\nDrag   move the map\nArrows, W A S D   choose\nEnter   go there\nM   close");
    }
    ImGui::PopTextWrapPos();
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
    std::string s = ",\"map\":" + std::to_string(map_) + ",\"mapZoom\":" + std::to_string(mapZoom_) + ",\"mapView\":[" + std::to_string(mapView_.x) + "," + std::to_string(mapView_.y) + "," + std::to_string(mapView_.z)
                  + "],\"mapPick\":\"" + (mapPick_ >= 0 && mapPick_ < static_cast<int>(district_->places().size()) ? district_->places()[static_cast<size_t>(mapPick_)].name : "") + "\",\"mapPins\":{";
    if (map_) for (size_t i = 0; i < mapPins_.size(); ++i) s += std::string(i ? "," : "") + "\"" + district_->places()[i].name + "\":[" + std::to_string(static_cast<int>(mapPins_[i].x)) + "," + std::to_string(static_cast<int>(mapPins_[i].y)) + "]";
    return s + "}";
}
} // namespace fr
