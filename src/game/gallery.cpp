// The gallery: recordings that were saved, with a name and a picture. They are kept by the browser, see `films` in web/shell.html.
#include "game/keys.h"
#include "game/app.h"
#include "game/film.h"
#include "game/look.h"
#include "platform/web.h"
#include <algorithm>
#include <cmath>
#include <ctime>

namespace fr {
namespace {
constexpr int kWide = 400, kTall = 225;                      // of a picture
constexpr ImVec4 kBlue(0.42f, 0.70f, 1.0f, 1), kRed(1.0f, 0.36f, 0.30f, 1);
std::string sizeOf(double bytes) { char b[24]; std::snprintf(b, sizeof b, bytes < 995e3 ? "%.0f KB" : "%.1f MB", bytes < 995e3 ? std::max(1.0, bytes / 1e3) : bytes / 1e6); return b; }
std::string dayOf(double ms) {
    static constexpr const char* months[] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
    const std::time_t t = static_cast<std::time_t>(ms / 1000);
    const std::tm* d = std::localtime(&t);
    return d ? std::string(months[d->tm_mon]) + " " + std::to_string(d->tm_mday) : "";
}
}

void App::openGallery() {
    if (!menu_) setMenu(true);
    map_ = false;
    board_ = Board::None;
    quick_ = true;
    pick_ = Pick::Recordings;
}

// Asks for a name first. The page does the asking, so that typing works as everywhere else and no key reaches the game.
void App::askToSave(std::shared_ptr<const Recorder::Clip> clip, const std::string& name) {
    if (!clip) return;
    if (!web::filmsKept()) { say("This browser does not let the game keep recordings"); return; }
    toSave_ = std::move(clip);
    renaming_ = 0;
    web::askName("Save this recording?", name.c_str(), "Save");
}

void App::named(const char* name) {
    std::string n = name ? name : "";
    n.erase(0, n.find_first_not_of(' '));
    n.erase(n.find_last_not_of(' ') + 1);
    if (n.empty()) { toSave_.reset(); renaming_ = 0; return; }
    if (renaming_ > 0) {
        for (Saved& s : saved_) if (s.id == renaming_) { s.name = n; web::filmRename(s.id, n.c_str()); }
        renaming_ = 0;
    } else if (toSave_) { saveName_ = n; saving_ = 1; }
}

// Done over a few frames, so that the screen can say so before the work begins.
void App::saveStep() {
    if (!saving_ || ++saving_ < 4) return;
    saving_ = 0;
    const auto clip = std::exchange(toSave_, nullptr);
    if (!clip) return;
    // Its picture: the moment when the most came down, or else the middle of it.
    const auto& ticks = clip->ticks;
    const int n = static_cast<int>(ticks.size());
    int best = n / 2;
    size_t most = 0;
    for (int i = 0; i < n; ++i) if (!ticks[static_cast<size_t>(i)]->fresh && ticks[static_cast<size_t>(i)]->made.size() > std::max<size_t>(most, 3)) { most = ticks[static_cast<size_t>(i)]->made.size(); best = i; }
    if (most) best = std::min(n - 1, best + Recorder::kRate / 2);
    auto before = std::exchange(show_, std::nullopt);
    const Camera cam = showCam_;
    const ShowView view = showView_;
    show_.emplace(clip);
    show_->go(static_cast<float>(best));
    const Walker& w = show_->tick().walker;
    const glm::vec4 focus = clip->focus.empty() ? glm::vec4(clip->middle, clip->spread) : clip->focus[std::min(static_cast<size_t>(best) / Recorder::kRate, clip->focus.size() - 1)];
    if (most) {                                              // from the player's side of it, a little higher
        glm::vec3 side = w.eye - glm::vec3(focus);
        side.y = 0;
        side = glm::length(side) > 1 ? glm::normalize(side) : glm::vec3(0, 0, 1);
        const glm::vec3 at = glm::vec3(focus) + (side + glm::vec3(0, 0.45f, 0)) * std::clamp(focus.w * 2.4f, 14.0f, 90.0f), to = glm::normalize(glm::vec3(focus) - at);
        showCam_.pos = glm::vec3(at.x, std::max(at.y, 1.6f), at.z);
        showCam_.rot = glm::angleAxis(std::atan2(-to.x, -to.z), glm::vec3(0, 1, 0)) * glm::angleAxis(std::asin(std::clamp(to.y, -1.0f, 1.0f)), glm::vec3(1, 0, 0));
        showView_ = ShowView::Circle;
    } else {
        showCam_.pos = w.eye;
        showCam_.rot = glm::angleAxis(w.yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(w.pitch, glm::vec3(1, 0, 0));
        showView_ = ShowView::Eyes;
    }
    showCam_.forward = showCam_.rot * glm::vec3(0, 0, -1);
    showCam_.fovY = 0.95f;
    items_.clear();
    collect(items_, 1);
    FrameView v;
    v.camPos = showCam_.pos;
    v.camRot = showCam_.rot;
    v.fovY = showCam_.fovY;
    v.sunDir = sunDirection();
    renderer_->picture(snap_, v, items_, kWide, kTall);
    show_ = std::move(before);
    showCam_ = cam;
    showView_ = view;
    keeping_ = clip;
    try { web::filmSave(saveName_.c_str(), clip->seconds(), toBytes(*clip), renderer_->read(snap_)); }
    catch (const std::bad_alloc&) { filmDone(false); }       // a very long one, and no memory left to pack it
}

void App::filmListed(double id, const char* name, float seconds, double bytes, const uint8_t* picture) {
    Saved s;
    s.id = id;
    s.name = name;
    s.seconds = seconds;
    s.bytes = bytes;
    renderer_->load(s.picture, picture, kWide, kTall);
    saved_.insert(std::upper_bound(saved_.begin(), saved_.end(), id, [](double a, const Saved& b) { return a > b.id; }), std::move(s));     // the newest first
}
void App::filmDone(bool ok) {
    const auto clip = std::exchange(keeping_, nullptr);
    if (ok) { recorder_.drop(clip); justTaped_ = false; }
    say(ok ? "Saved in your gallery" : "There is no room left to save it. Delete an older one and try again");
}
void App::filmRead(const uint8_t* data, size_t n) {
    const auto clip = data ? fromBytes({data, n}) : nullptr;
    const double id = std::exchange(opening_, 0);
    if (!clip) { say("This recording cannot be opened"); return; }
    const bool next = show_ && showing_ == kFilm;            // from one to the next
    if (!next && (!menu_ || !quick_)) return;                // the player went on to something else
    for (const Saved& s : saved_) if (s.id == id) filmName_ = s.name;
    film_ = clip;
    filmId_ = id;
    if (!next) { backTo_ = fromHome_ ? 2 : 1; fromHome_ = false; }
    openReplay(kFilm);
}

void App::nextFilm() {
    if (opening_) return;
    size_t i = 0;
    while (i < saved_.size() && saved_[i].id != filmId_) ++i;
    if (saved_.size() < 2) { say("This is the only one so far"); return; }
    opening_ = saved_[(i + 1) % saved_.size()].id;
    web::filmOpen(opening_);
}

// Start, watch, save, name and delete.
void App::replayButtons(float full) {
    const auto& tapes = recorder_.tapes();
    const int across = full > 620 ? 2 : 1;
    const float w = (full - 10.0f * static_cast<float>(across - 1)) / static_cast<float>(across), keep = 52;
    const bool can = web::filmsKept();
    auto watch = [&](int which, const char* picture, const std::string& name, const std::string& about, bool there, bool on) {      // to watch it, and beside that to save it
        ImGui::PushID(which + 10);
        ImGui::BeginDisabled(!there);
        const bool hit = card(picture, name.c_str(), about.c_str(), {w - keep - 6, 66}, on, kBlue);
        ImGui::SameLine(0, 6);
        ImGui::BeginDisabled(!can || saving_ || keeping_);
        const bool save = button(icon::kSave, ("##Save " + name).c_str(), {keep, 66});
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) ImGui::SetTooltip(can ? "Save it in the gallery" : "This browser does not let the game keep recordings");
        ImGui::EndDisabled();
        ImGui::EndDisabled();
        ImGui::PopID();
        if (save) askToSave(which == kLast ? recorder_.last() : which == kBest ? recorder_.best() : tapes[static_cast<size_t>(which)], which == kLast ? "Last minute" : which == kBest ? "Biggest collapse" : name);
        if (hit) openReplay(which);
        return hit;
    };
    int cell = 0;
    auto next = [&] { if (cell++ % across) ImGui::SameLine(0, 10); };
    if (!fromHome_) {
        next();
        if (watch(kLast, icon::kHistory, "Last minute", keys::word("What just happened. {Y} does the same").c_str(), true, false)) return;
        next();
        if (watch(kBest, icon::kTrophy, "Biggest collapse", recorder_.best() ? "Until the rubble lay still" : "Nothing big has fallen yet", recorder_.best() != nullptr, false)) return;
        for (size_t i = 0; i < tapes.size(); ++i) {
            next();
            if (watch(static_cast<int>(i), icon::kFilm, tapes[i]->name, clockTime(tapes[i]->seconds()) + " long, not saved", true, justTaped_ && i + 1 == tapes.size())) return;
        }
    }
    double all = 0;
    for (const Saved& s : saved_) all += s.bytes;
    title(saved_.empty() ? "Your gallery" : ("Your gallery,  " + std::to_string(saved_.size()) + (saved_.size() == 1 ? " recording,  " : " recordings,  ") + sizeOf(all)).c_str());
    if (!can) {
        ImGui::PushTextWrapPos(full);
        ImGui::TextColored(kRed, "This browser does not let the game keep recordings here. You can still watch the last three until you close the page.");
        ImGui::PopTextWrapPos();
        return;
    }
    if (saving_ || keeping_) ImGui::TextColored(kAccent, "Saving...");
    else if (saved_.empty()) ImGui::TextColored(kQuiet, fromHome_ ? "Nothing saved yet. Record something while you play: Q, Start recording." : "Nothing saved yet. Stop a recording, or press the disk beside one, and give it a name.");
    const int row = full > 860 ? 3 : full > 520 ? 2 : 1;
    const float tw = (full - 12.0f * static_cast<float>(row - 1)) / static_cast<float>(row), th = tw * 9 / 16;
    ImDrawList* d = ImGui::GetWindowDrawList();
    for (size_t i = 0; i < saved_.size(); ++i) {
        const Saved& s = saved_[i];
        if (i % static_cast<size_t>(row)) ImGui::SameLine(0, 12);
        ImGui::PushID(static_cast<int>(i) + 100);
        ImGui::BeginGroup();
        const ImVec2 a = ImGui::GetCursorScreenPos(), b(a.x + tw, a.y + th);
        const bool hit = ImGui::InvisibleButton("watch", {tw, th}, ImGuiButtonFlags_EnableNav), hot = ImGui::IsItemHovered();
        if (ImGui::IsItemVisible()) spots()["Watch " + s.name] = {(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f};
        d->AddRectFilled(a, {b.x, b.y + 56}, col(kField), 10);
        d->AddImageRounded(static_cast<ImTextureID>(s.picture.tex), a, b, {0, 1}, {1, 0}, IM_COL32_WHITE, 10, ImDrawFlags_RoundCornersTop);
        if (hot || opening_ == s.id || (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)) {
            d->AddRectFilled(a, b, IM_COL32(0, 0, 0, 90), 10, ImDrawFlags_RoundCornersTop);
            d->AddCircleFilled({(a.x + b.x) * 0.5f, (a.y + b.y) * 0.5f}, 27, col(kAccent));
            picto(d, opening_ == s.id ? icon::kClock : icon::kPlay, {(a.x + b.x) * 0.5f + 1, (a.y + b.y) * 0.5f}, 26, col(kOnAccent));
            ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
        }
        const std::string time = clockTime(s.seconds);
        const float lw = font_->CalcTextSizeA(14, 9999, 0, time.c_str()).x;
        d->AddRectFilled({b.x - lw - 20, b.y - 28}, {b.x - 8, b.y - 7}, IM_COL32(6, 8, 11, 210), 5);
        d->AddText(font_, 14, {b.x - lw - 14, b.y - 25}, col(kInk), time.c_str());
        d->AddRect(a, {b.x, b.y + 56}, col(kInk, hot ? 0.24f : 0.08f), 10);
        const bool sure = dropping_ == s.id;
        bool gone = false;
        if (sure) {
            const float half = (tw - 24) / 2;
            ImGui::SetCursorScreenPos({a.x + 8, b.y + 10});
            gone = button(icon::kTrash2, "Delete it", {half, 36}, {.on = true, .tone = kRed});
            ImGui::SameLine(0, 8);
            if (button(nullptr, "Keep it", {half, 36})) dropping_ = 0;
        } else {
            d->PushClipRect(a, {b.x - 88, b.y + 56}, true);
            d->AddText(font_, 17, {a.x + 14, b.y + 9}, col(kInk), s.name.c_str());
            d->AddText(font_, 13.5f, {a.x + 14, b.y + 31}, col(kQuiet), (dayOf(s.id) + ",  " + sizeOf(s.bytes)).c_str());
            d->PopClipRect();
            ImGui::SetCursorScreenPos({b.x - 84, b.y + 10});
            if (button(icon::kPencil, ("##Rename " + s.name).c_str(), {36, 36}, {.bare = true})) { renaming_ = s.id; web::askName("New name", s.name.c_str(), "Rename"); }
            ImGui::SameLine(0, 4);
            if (button(icon::kTrash2, ("##Delete " + s.name).c_str(), {36, 36}, {.bare = true})) dropping_ = s.id;
        }
        ImGui::SetCursorScreenPos({a.x, b.y + 56});
        ImGui::Dummy({tw, 4});
        ImGui::EndGroup();
        ImGui::PopID();
        if (gone) {
            web::filmDelete(s.id);
            renderer_->drop(saved_[i].picture);
            saved_.erase(saved_.begin() + static_cast<long>(i));
            dropping_ = 0;
            return;
        }
        if (hit && !opening_) { opening_ = s.id; web::filmOpen(s.id); }
    }
}
} // namespace fr
