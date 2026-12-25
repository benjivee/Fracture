// Watching a collapse again: the world stands still meanwhile, and a camera moves freely through the recording.
// What is kept, and how, is in recorder.cpp.
#include "game/app.h"
#include "game/look.h"
#include <imgui.h>
#include <algorithm>
#include <cmath>

namespace fr {
namespace {
constexpr float kSpeeds[] = {0.25f, 0.10f, 1.0f, 0.5f};
constexpr const char* kSpeedNames[] = {"Quarter speed", "A tenth of the speed", "Full speed", "Half speed"};
constexpr const char* kViewNames[] = {"Circling", "Flying", "Through your eyes"};
std::string clockTime(float s) { char b[16]; std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(s) / 60, static_cast<int>(s) % 60); return b; }
glm::quat turned(float yaw, float pitch) { return glm::angleAxis(yaw, glm::vec3(0, 1, 0)) * glm::angleAxis(pitch, glm::vec3(1, 0, 0)); }
} // namespace

Walker App::walker() const {
    return {player_->feet(1), player_->velocity(), player_->eye(1), player_->yaw(), player_->bodyYaw(), player_->pitch(), player_->stride(), player_->crouchAmount(),
            player_->onGround(), grabber_->held() != kNoObject, garage_->driven() != nullptr};
}

// Which one: kLast, kBest, or the number of a recording.
void App::openReplay(int which) {
    const auto& tapes = recorder_.tapes();
    const auto clip = which == kBest ? recorder_.best() : which == kLast ? recorder_.last() : which < static_cast<int>(tapes.size()) ? tapes[static_cast<size_t>(which)] : nullptr;
    if (!clip) { say(which == kBest ? "Nothing big has come down yet. Knock a building over first" : "Nothing to show yet"); return; }
    if (menu_) setMenu(false);
    const bool again = show_.has_value();
    show_.emplace(clip);
    // A recording runs from its start at full speed through your eyes. The others are there to look at a collapse.
    if (!again || (which >= 0) != (showing_ >= 0)) { showSpeed_ = which >= 0 ? 2 : 0; showView_ = which >= 0 ? ShowView::Eyes : ShowView::Circle; }
    showing_ = which;
    if (which >= 0 && which + 1 == static_cast<int>(tapes.size())) justTaped_ = false;
    paused_ = false;
    shown_.clear();
    showHums_.clear();
    sound_.log = effects_.log = nullptr;                     // or the replay would be recorded too
    // Start on the player's side of it, far enough away to see all of it.
    showMid_ = clip->focus.empty() ? glm::vec4(clip->middle, clip->spread) : clip->focus[0];
    const glm::vec3 to = clip->ticks[static_cast<size_t>(clip->from)]->walker.eye - glm::vec3(showMid_);
    orbit_ = {std::atan2(to.x, to.z), 0.38f};
    away_ = std::clamp(showMid_.w * 2.6f, 16.0f, 130.0f);
    lift_ = 0;
    seek(static_cast<float>(clip->from));
    aimReplay(0, {});
    releaseKeys();
}

void App::closeReplay() {
    show_.reset();
    shown_.clear();
    showHums_.clear();
    sound_.log = effects_.log = &recorder_.cues;
    releaseKeys();
    bank_ = 0;
}

// Jumps to a moment. The dust of the seconds before it is worked out again, so that it hangs where it hung.
void App::seek(float to) {
    show_->go(to);
    shown_.clear();
    showHums_.clear();
    const auto& ticks = show_->clip().ticks;
    const int now = std::min(static_cast<int>(show_->at()) + 1, static_cast<int>(ticks.size()) - 1);
    for (int i = std::max(0, now - 4 * Recorder::kRate); i <= now; ++i) {
        for (const Cue& c : ticks[static_cast<size_t>(i)]->cues) shown_.repeat(c);
        shown_.step(1.0f / Recorder::kRate, phys_.gravity);
    }
}

// Moves the camera of the replay.
void App::aimReplay(float dt, const Input& in) {
    // In a recording the action moves about, and the camera follows it.
    if (const auto& focus = show_->clip().focus; !focus.empty()) {
        const glm::vec4 want = focus[std::min(static_cast<size_t>(show_->at()) / Recorder::kRate, focus.size() - 1)];
        showMid_ = dt <= 0 || glm::distance(glm::vec3(want), glm::vec3(showMid_)) > 120 ? want : showMid_ + (want - showMid_) * (1 - std::exp(-1.5f * dt));
    }
    const glm::vec3 mid(showMid_);
    if (in.view) showView_ = static_cast<ShowView>((static_cast<int>(showView_) + 1) % 3);
    if (showView_ != ShowView::Fly && (in.move.move != glm::vec2(0) || in.move.jump || in.move.crouch)) showView_ = ShowView::Fly;      // moving means: let me fly
    if (showView_ == ShowView::Circle) {
        orbit_.x += in.look.x + 0.10f * dt;
        orbit_.y = std::clamp(orbit_.y - in.look.y, 0.03f, 1.45f);
        away_ = std::clamp(away_ * std::pow(0.88f, in.wheel), 5.0f, 260.0f);
        // Something in the way, such as the next building: look over it.
        auto from = [&](float pitch) { return mid + turned(orbit_.x, -pitch) * glm::vec3(0, 0, away_); };
        const float pitch = std::min(orbit_.y + lift_, 1.45f);
        const glm::vec3 eye = from(pitch), way = glm::normalize(mid - eye);
        const auto hit = physics_->raycast(eye, way, away_);
        const bool blocked = hit && hit->distance < away_ - showMid_.w * 1.3f - 4;
        if (dt <= 0) { for (int i = 0; i < 12 && [&] { const glm::vec3 e = from(orbit_.y + lift_); const auto h = physics_->raycast(e, glm::normalize(mid - e), away_); return h && h->distance < away_ - showMid_.w * 1.3f - 4; }(); ++i) lift_ = std::min(lift_ + 0.09f, 1.45f - orbit_.y); }
        else if (blocked) lift_ = std::min(lift_ + 0.9f * dt, 1.45f - orbit_.y);
        else if (lift_ > 0) {
            const glm::vec3 lower = from(pitch - 0.12f);
            const auto h = physics_->raycast(lower, glm::normalize(mid - lower), away_);
            if (!h || h->distance > away_ - showMid_.w * 1.3f - 4) lift_ = std::max(0.0f, lift_ - 0.25f * dt);
        }
        showCam_.pos = from(std::min(orbit_.y + lift_, 1.45f));
        showCam_.pos.y = std::max(showCam_.pos.y, 0.6f);
        const glm::vec3 to = glm::normalize(mid - showCam_.pos);
        showTurn_ = {std::atan2(-to.x, -to.z), std::asin(std::clamp(to.y, -1.0f, 1.0f))};
    } else if (showView_ == ShowView::Fly) {
        showTurn_.x += in.look.x;
        showTurn_.y = std::clamp(showTurn_.y + in.look.y, -1.55f, 1.55f);
        const glm::vec3 go = turned(showTurn_.x, showTurn_.y) * glm::vec3(in.move.move.x, 0, -in.move.move.y) + glm::vec3(0, (in.move.jump ? 1.0f : 0.0f) - (in.move.crouch ? 1.0f : 0.0f), 0);
        flight_ += (go * (in.move.sprint ? 45.0f : 15.0f) - flight_) * (1 - std::exp(-7 * dt));
        showCam_.pos += flight_ * dt;
        showCam_.pos.y = std::clamp(showCam_.pos.y, 0.4f, 300.0f);
    } else {
        const Walker &a = show_->tickBefore().walker, &b = show_->tick().walker;
        const float k = show_->share();
        showCam_.pos = glm::mix(a.eye, b.eye, k);
        showTurn_ = {a.yaw + std::remainder(b.yaw - a.yaw, 6.2831853f) * k, glm::mix(a.pitch, b.pitch, k)};
    }
    if (showView_ != ShowView::Fly) flight_ = glm::vec3(0);
    showCam_.rot = turned(showTurn_.x, showTurn_.y);
    showCam_.forward = showCam_.rot * glm::vec3(0, 0, -1);
    showCam_.fovY = glm::radians(user_.fov) * 0.72f;
}

// One frame of the replay, in place of the game.
void App::replay(float dt, const Input& in) {
    if (in.replay || in.menu || in.map || in.picker || in.board) { closeReplay(); return; }
    if (in.stats) user_.showStats = !user_.showStats;
    if (in.detonate) {                                       // the next one: the recordings, the biggest collapse, the last minute
        const int tapes = static_cast<int>(recorder_.tapes().size());
        int to = showing_;
        do to = to == kLast ? (tapes ? 0 : kBest) : to == kBest ? kLast : to + 1 < tapes ? to + 1 : kBest; while (to == kBest && !recorder_.best());
        if (to != showing_ && (to != kLast || recorder_.last())) openReplay(to); else say("This is the only one so far");
    }
    if (in.slow) { showSpeed_ = (showSpeed_ + 1) % static_cast<int>(std::size(kSpeeds)); say(kSpeedNames[showSpeed_]); }
    const bool over = show_->at() >= show_->end();
    if (in.turn || (in.throwIt && over)) { seek(static_cast<float>(show_->clip().from)); paused_ = false; }
    else if (in.throwIt) paused_ = !paused_;
    const float jump = std::max(1.5f, show_->clip().seconds() / 25) * Recorder::kRate;      // further in a long one
    if (in.spawn) seek(show_->at() - jump);
    if (in.remove) seek(show_->at() + jump);

    const float run = paused_ ? 0 : dt * kSpeeds[showSpeed_];
    const int first = show_->go(show_->at() + run * Recorder::kRate), last = static_cast<int>(show_->at()) + 1;
    sound_.volume = user_.volume;
    sound_.muted = user_.muted;
    sound_.listen(showCam_.pos, showCam_.rot * glm::vec3(1, 0, 0), std::sqrt(kSpeeds[showSpeed_]));
    const auto& ticks = show_->clip().ticks;
    for (int i = first; i <= last && i < static_cast<int>(ticks.size()); ++i) {
        bool loops = false;
        for (const Cue& c : ticks[static_cast<size_t>(i)]->cues) {
            shown_.repeat(c);
            if (c.kind == Cue::Note) sound_.play(static_cast<Snd>(c.what), c.at, c.size, c.life, c.color.x);
            else if (c.kind == Cue::Hum) { if (!loops) showHums_.clear(); loops = true; showHums_.push_back(c); }
        }
        if (loops) humAt_ = i;
    }
    if (last - humAt_ > 9) showHums_.clear();                // these are asked for again as long as they last
    if (run > 0) for (const Cue& c : showHums_) sound_.hum(static_cast<Loop>(c.what), c.at, c.size, c.life, c.color.x);
    sound_.flush();
    shown_.step(run, phys_.gravity);
    aimReplay(dt, in);

    const Canvas page = beginPage(dt);
    drawReplay();
    drawFlash(show_->tick().clouds, showCam_.pos);
    ImGui::Render();
    alpha_ = show_->share();
    items_.clear();
    dust_.clear();
    collect(items_, alpha_);
    const Recorder::Tick& t = show_->tick();
    drawDisasters(items_, dust_, {t.tornado, t.meteors, t.nukes, t.clouds, t.scars}, show_->at() / Recorder::kRate, showCam_.pos);
    shown_.collect(items_, dust_, showCam_.pos);
    showGloom_ += ((t.tornado ? 1.0f : 0.0f) - showGloom_) * (1 - std::exp(-2 * dt));
    paint(showCam_, page, showGloom_);
}

// The bar at the bottom: where in the recording this is, and when how much broke.
void App::drawReplay() {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const auto& clip = show_->clip();
    const float mid = sz.x * 0.5f, wide = std::min(720.0f, sz.x - 48), x0 = mid - wide * 0.5f, y = sz.y - 74;
    d->AddRectFilled({x0 - 14, y - 50}, {x0 + wide + 14, sz.y - 16}, col(kPanel, 0.80f), 8);
    const std::string name = "REPLAY   " + (showing_ == kBest ? "Biggest collapse" : showing_ >= 0 ? clip.name : "Last " + std::to_string(static_cast<int>(clip.seconds() + 0.5f)) + " seconds");
    d->AddText(font_, 18, {x0, y - 42}, col(kInk), name.c_str());
    char b[90];
    const bool over = show_->at() >= show_->end();
    std::snprintf(b, sizeof b, "%s   |   %s   |   %s of %s", over ? "The end" : paused_ ? "Paused" : kSpeedNames[showSpeed_], kViewNames[static_cast<int>(showView_)], clockTime(show_->at() / Recorder::kRate).c_str(), clockTime(clip.seconds()).c_str());
    d->AddText(font_, 14, {x0 + wide - font_->CalcTextSizeA(14, 9999, 0, b).x, y - 39}, over || paused_ ? col(kAccent) : col(kQuiet), b);
    constexpr int kBars = 90;
    float bars[kBars] = {}, most = 1;
    const size_t n = clip.ticks.size();
    for (size_t i = 0; i < n; ++i) if (!clip.ticks[i]->fresh) bars[i * kBars / n] += static_cast<float>(clip.ticks[i]->made.size());
    for (float v : bars) most = std::max(most, v);
    const float done = show_->at() / std::max(1.0f, show_->end());
    for (int i = 0; i < kBars; ++i) {
        const float a = x0 + wide * static_cast<float>(i) / kBars, h = 2 + 15 * std::sqrt(bars[i] / most);
        d->AddRectFilled({a, y + 6 - h}, {a + wide / kBars - 1.5f, y + 6}, static_cast<float>(i) / kBars <= done ? col(kAccent) : col(kInk, 0.28f), 1);
    }
    const float px = x0 + wide * done;
    d->AddRectFilled({px - 1.5f, y - 13}, {px + 1.5f, y + 10}, col(kInk), 1);
    const char* keys = sz.x > 760 ? "F  pause    Z / X  back, forward    T  speed    C  camera    WASD, Space, V  fly    R  again    B  next clip    Q  leave" : "F pause   Z/X back, forward   T speed   C camera   R again   Q leave";
    const float w = font_->CalcTextSizeA(14, 9999, 0, keys).x;
    d->AddText(font_, 14, {mid - w * 0.5f, y + 22}, col(kInk, 0.85f), keys);
    if (messageTime_ > 0 && !message_.empty()) {
        const float m = font_->CalcTextSizeA(17, 9999, 0, message_.c_str()).x;
        d->AddText(font_, 17, {mid - m * 0.5f, y - 78}, col(kInk, std::min(1.0f, messageTime_ * 2)), message_.c_str());
    }
}

// Start and stop recording, and everything that can be watched again.
void App::replayButtons(float full) {
    const auto& tapes = recorder_.tapes();
    const float w = (full - 16) / 3;
    auto note = [&](size_t i) { const ImVec2 p = ImGui::GetCursorScreenPos(); replayAt_[i] = {static_cast<int>(p.x + w * 0.5f), static_cast<int>(p.y + 14)}; };
    note(0);
    if (!recorder_.taping()) {
        if (choice("Start recording", false, {w, 0})) startRecording();
    } else if (choice(("Stop recording   " + clockTime(recorder_.tapeSeconds())).c_str(), true, {w, 0})) {
        recorder_.stopTape();                                // the button to watch it appears below
        justTaped_ = true;
    }
    ImGui::SameLine(0, 8);
    note(1);
    ImGui::BeginDisabled(!recorder_.best());
    if (choice(recorder_.best() ? "Biggest collapse" : "No collapse yet", false, {w, 0})) openReplay(kBest);
    ImGui::EndDisabled();
    ImGui::SameLine(0, 8);
    note(2);
    if (choice("Last minute   (Y)", false, {w, 0})) openReplay(kLast);
    if (show_) return;
    for (size_t i = 0; i < tapes.size(); ++i) {
        if (i) ImGui::SameLine(0, 8);
        note(3 + i);
        if (choice((tapes[i]->name + "   " + clockTime(tapes[i]->seconds())).c_str(), justTaped_ && i + 1 == tapes.size(), {w, 0})) { openReplay(static_cast<int>(i)); return; }
    }
    if (tapes.empty()) {                                     // as high as the row of buttons, so that nothing moves when it comes
        ImGui::AlignTextToFramePadding();
        ImGui::TextColored(kQuiet, "Your recordings appear here, the last three");
    }
}

void App::startRecording() {
    recorder_.startTape();
    justTaped_ = false;
    setMenu(false);
    say("Recording. Press Q to stop");
}

// The red light, while recording.
void App::drawRecording(float y) {
    if (!recorder_.taping()) return;
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const float mid = ImGui::GetIO().DisplaySize.x * 0.5f, full = recorder_.tapeFull();
    std::string text = "REC   " + clockTime(recorder_.tapeSeconds());
    if (full > 0.5f) text += "   " + std::to_string(static_cast<int>(full * 100)) + "% full";
    const float w = font_->CalcTextSizeA(15, 9999, 0, text.c_str()).x + 44;
    d->AddRectFilled({mid - w * 0.5f, y}, {mid + w * 0.5f, y + 26}, col(kPanel, 0.80f), 8);
    d->AddCircleFilled({mid - w * 0.5f + 16, y + 13}, 5.5f, IM_COL32(235, 40, 30, std::fmod(clock_, 1.0f) < 0.6f ? 255 : 90));
    d->AddText(font_, 15, {mid - w * 0.5f + 30, y + 5}, full > 0.85f ? col(kAccent) : col(kInk), text.c_str());
}
} // namespace fr
