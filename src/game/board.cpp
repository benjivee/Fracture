// The job board, the job in progress and its result, research and awards.
#include "game/app.h"
#include "game/look.h"
#include "platform/web.h"
#include <algorithm>
#include <cmath>
#include <cstdio>

namespace fr {
namespace {
constexpr ImVec4 kGold(1.00f, 0.74f, 0.20f, 1), kGood(0.45f, 0.85f, 0.45f, 1), kBad(1.00f, 0.38f, 0.28f, 1);
constexpr float kLate = 0.45f;                   // seconds before the buttons of the result work, so that a click meant for the game is not one for them

void star(ImDrawList* d, ImVec2 c, float r, bool on) {
    ImVec2 p[10];
    for (int i = 0; i < 10; ++i) {
        const float a = -1.5708f + static_cast<float>(i) * 0.62832f, k = i % 2 ? r * 0.45f : r;
        p[i] = {c.x + std::cos(a) * k, c.y + std::sin(a) * k};
    }
    if (on) d->AddConcavePolyFilled(p, 10, col(kGold));
    else d->AddPolyline(p, 10, col(kInk, 0.35f), ImDrawFlags_Closed, 1.4f);
}
void stars(int n, float r) {                     // three in a row, as part of the text
    const ImVec2 at = ImGui::GetCursorScreenPos();
    for (int i = 0; i < 3; ++i) star(ImGui::GetWindowDrawList(), {at.x + r + static_cast<float>(i) * r * 2.3f, at.y + r}, r, i < n);
    ImGui::Dummy({r * 6.6f, r * 2});
}
std::string dollars(int n) {
    std::string s = std::to_string(n);
    for (int i = static_cast<int>(s.size()) - 3; i > 0; i -= 3) s.insert(static_cast<size_t>(i), ",");
    return "$" + s;
}
std::string clock(float t) {
    char b[24];
    std::snprintf(b, sizeof b, "%d:%02d", static_cast<int>(t) / 60, static_cast<int>(t) % 60);
    return b;
}
std::string unit(const Job& j) { return j.goal == Goal::Throw ? " m" : j.goal == Goal::Count ? " parts" : "%"; }
const Job* find(const std::string& id) {
    for (const Job& j : jobs()) if (id == j.id) return &j;
    return nullptr;
}
Tool firstTool(const Job& j) {
    for (Tool t : {Tool::Hammer, Tool::Charges, Tool::Cutter, Tool::Gravity, Tool::Repair}) if (j.tools & bit(t)) return t;
    return Tool::Hands;
}
} // namespace

void App::keep() { kept_ = web::store("fracture-career", career_.write()); }

// Research that counts everywhere.
void App::applyResearch() {
    const Kit k = career_.kit();
    breaker_->cutSpeed = k.cutter;
    breaker_->fuseGap = k.fuse ? fuseGap_ : 0.09f;
    mender_->speed = k.mender;
    grabber_->gunPower = k.gun;
}

void App::openBoard(Board b) {
    setMenu(true);
    quick_ = false;
    board_ = b;
    boardTime_ = 0;
    enter_ = false;
    scrollTo_ = true;
    sure_ = false;
}

// The board from the keyboard: up and down choose a job, left and right a page, Enter starts.
void App::boardKey(const std::string& k) {
    if (k == "Enter") enter_ = true;
    if (board_ != Board::List) return;
    const int page = static_cast<int>(boardTab_) + (k == "ArrowRight" || k == "KeyD") - (k == "ArrowLeft" || k == "KeyA");
    boardTab_ = static_cast<Tab>(std::clamp(page, 0, 3));
    const int step = (k == "ArrowDown" || k == "KeyS") - (k == "ArrowUp" || k == "KeyW");
    if (!step || (boardTab_ != Tab::Jobs && boardTab_ != Tab::Challenges)) return;
    std::vector<const Job*> row;
    for (const Job& j : jobs()) if (j.challenge == (boardTab_ == Tab::Challenges)) row.push_back(&j);
    for (size_t i = 0; i < row.size(); ++i)
        if (chosen_ == row[i]->id) { chosen_ = row[static_cast<size_t>(std::clamp(static_cast<int>(i) + step, 0, static_cast<int>(row.size()) - 1))]->id; break; }
    scrollTo_ = true;
}

void App::startJob(const Job& j) {
    board_ = Board::None;
    if (!own_) own_ = Own{breaker_->hammerForce, breaker_->chargeSize, destruction_->energyScale, grabber_->strength, phys_};
    const Kit k = career_.kit();
    breaker_->hammerForce = k.hammer;
    breaker_->chargeSize = k.charge;
    destruction_->energyScale = 1;
    grabber_->strength = 1;
    phys_ = {};
    physics_->apply(phys_);
    reset();
    work_.begin(j, k, *destruction_);
    breaker_->limit = breaker_->budget = work_.charges();
    acted_ = false;
    workTime_ = 0;
    slow_ = false;
    tool_ = firstTool(j);
    chosen_ = j.id;
    // Look at the building the job is about.
    float yaw = -1.5708f;
    glm::vec3 to(0);
    int n = 0;
    for (size_t i = 0; i < destruction_->sites().size(); ++i) if (work_.target(i)) { to += destruction_->sites()[i].centre; ++n; }
    if (n) { to = to / static_cast<float>(n) - j.from; yaw = std::atan2(-to.x, -to.z); }
    player_->teleport(j.from, yaw, 0.06f);
    count();
    setMenu(false);
    say(goalText(j));
}

void App::closeJob() {
    breaker_->limit = Breaker::kMaxCharges;
    breaker_->budget = 1 << 30;
    if (!own_) return;
    breaker_->hammerForce = own_->hammer;
    breaker_->chargeSize = own_->charge;
    destruction_->energyScale = own_->brittle;
    grabber_->strength = own_->strength;
    phys_ = own_->phys;
    own_.reset();
    if (garage_->vehicles().empty()) parkVehicles();
}
void App::leaveJob() {
    if (work_.active()) say("Back to free play");
    work_.leave();
    closeJob();
}

void App::workOn(float dt) {
    boardTime_ += dt;
    applyResearch();
    if (toastTime_ > 0 && (toastTime_ -= dt) <= 0 && !toasts_.empty()) toasts_.erase(toasts_.begin());
    if (toastTime_ <= 0 && !toasts_.empty()) toastTime_ = 4;
    if (!work_.active()) { acted_ = false; return; }
    // The clock runs on simulated time, so a slow computer costs nothing, and it stops while a menu is open.
    work_.step({workTime_, acted_, breaker_->placed(), breaker_->waiting() + work_.flying()}, whole_);
    workTime_ = 0;
    acted_ = false;
    if (work_.active()) return;
    const Job& j = *work_.job();
    const bool contest = j.challenge && j.goal != Goal::Restore;
    result_ = career_.finish(j, work_.state() == Work::State::Won ? work_.stars() : 0, contest ? work_.done() : 0);
    closeJob();
    if (result_.stars == 3) award("perfect");
    if (career_.stars() >= 30) award("stars30");
    if (career_.stars() == static_cast<int>(jobs().size()) * 3) award("all");
    keep();
    grabber_->release();
    openBoard(Board::Result);
}

void App::award(const char* id) {
    if (!career_.grant(id)) return;
    for (const Award& a : awards()) if (std::string_view(a.id) == id) toasts_.push_back(std::string("Award: ") + a.name + "   +" + dollars(a.pay));
    keep();
}

// Awards count in free play and on jobs alike.
void App::watch() {
    const auto& sites = destruction_->sites();
    if (lowest_.size() != sites.size()) { lowest_ = whole_; losses_.clear(); }
    const bool restoring = work_.job() && work_.job()->goal == Goal::Restore;          // that damage was done for the player
    int gone = 0;
    for (size_t i = 0; i < sites.size(); ++i) {
        if (!sites[i].planned) continue;
        lowest_[i] = std::min(lowest_[i], whole_[i]);
        if (sites[i].small) continue;
        gone += sites[i].planned - whole_[i];
        if (whole_[i] * 2 < sites[i].planned && !restoring && career_.felled.insert(sites[i].name).second) {
            const size_t n = career_.felled.size();
            if (n >= 1) award("down1");
            if (n >= 5) award("down5");
            if (n >= 15) award("down15");
            if (sites[i].name == "Skyline tower" || sites[i].name == "Harbour tower") award("tower");
            keep();
        }
    }
    losses_.push_back({clock_, gone});
    while (losses_.front().first < clock_ - 10) losses_.erase(losses_.begin());
    if (!restoring && gone - losses_.front().second >= 200) award("clean");
    if (std::any_of(pumps_.begin(), pumps_.end(), [&](ObjectId i) { return !physics_->get(i); })) award("boom");
    // A car counts as wrecked once its frame is gone.
    const auto cars = static_cast<int>(std::count_if(physics_->objects().begin(), physics_->objects().end(), [](const Object& o) { return o.alive && std::string_view(o.desc.name) == "Car"; }));
    if (cars < parkedCars_) award("car");
    parkedCars_ = cars;
    if (gatehouse_ >= 0 && sinceCrane_ < 9 && whole_[static_cast<size_t>(gatehouse_)] < sites[static_cast<size_t>(gatehouse_)].planned && losses_.size() > 1 && gone > losses_[losses_.size() - 2].second) award("ball");
    if (const ObjectId h = grabber_->held(); h != kNoObject && grabber_->byGun() && cars_ >= 0 && destruction_->siteOf(h) == cars_) award("lift");
    if (const glm::vec3 f = player_->feet(1); f.y > 4.5f && std::abs(f.x - 178) < 12 && std::abs(f.z - 32) < 8) award("view");
}

const Job* App::nextJob() const {
    const Job* now = work_.job();
    bool after = false;
    for (int round = 0; round < 2; ++round)
        for (const Job& j : jobs()) {
            if (&j == now) { after = true; continue; }
            if (after && career_.open(j) && career_.best(j.id) == 0 && now && j.challenge == now->challenge) return &j;
        }
    for (const Job& j : jobs()) if (&j != now && career_.open(j) && career_.best(j.id) == 0) return &j;
    return nullptr;
}

// ---------------------------------------------------------------- on screen while playing

void App::drawJob() {
    ImDrawList* d = ImGui::GetBackgroundDrawList();
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    const float mid = sz.x * 0.5f;
    if (toastTime_ > 0 && !toasts_.empty()) {
        const float w = font_->CalcTextSizeA(18, 9999, 0, toasts_[0].c_str()).x + 74, y = work_.active() ? 176.0f : 56.0f, a = std::min(1.0f, toastTime_ * 2);
        d->AddRectFilled({mid - w / 2, y}, {mid + w / 2, y + 40}, col(kPanel, 0.92f * a), 8);
        d->AddRect({mid - w / 2, y}, {mid + w / 2, y + 40}, col(kGold, 0.7f * a), 8, 0, 1.4f);
        star(d, {mid - w / 2 + 24, y + 20}, 9, true);
        d->AddText(font_, 18, {mid - w / 2 + 44, y + 11}, col(kInk, a), toasts_[0].c_str());
    }
    if (!work_.active()) return;
    const Job& j = *work_.job();
    const float w = std::min(430.0f, sz.x - 40), x = mid - w / 2, y = 16;
    d->AddRectFilled({x, y}, {x + w, y + 118}, col(kPanel, 0.86f), 9);
    d->AddText(font_, 18, {x + 16, y + 10}, col(kInk), goalText(j).c_str());
    // What there is so far, and the mark to reach.
    const float target = static_cast<float>(j.target), full = j.goal == Goal::Count || j.goal == Goal::Throw ? static_cast<float>(j.third.value) : 100, done = static_cast<float>(work_.done());
    const float bx = x + 16, bw = w - 32, by = y + 38;
    d->AddRectFilled({bx, by}, {bx + bw, by + 12}, col(kInk, 0.13f), 4);
    d->AddRectFilled({bx, by}, {bx + bw * std::clamp(done / full, 0.0f, 1.0f), by + 12}, col(done >= target ? kGood : kAccent), 4);
    if (target < full) d->AddRectFilled({bx + bw * target / full - 1, by - 3}, {bx + bw * target / full + 1, by + 15}, col(kInk));
    std::string line = std::to_string(work_.done()) + unit(j);
    if (j.challenge && career_.score(j.id)) line += "  (best " + std::to_string(career_.score(j.id)) + ")";
    if (work_.flying()) { char b[32]; std::snprintf(b, sizeof b, "   %.0f m", static_cast<double>(work_.thrown())); line += b; }
    if (work_.charges()) line += "    Charges left " + std::to_string(work_.charges() - work_.used());
    if (j.keep) line += std::string("    ") + j.keep + " " + std::to_string(work_.kept()) + "%";
    d->AddText(font_, 15, {bx, by + 18}, j.keep && work_.kept() < j.keepShare + 5 ? col(kBad) : col(kInk, 0.9f), line.c_str());
    const std::string t = work_.state() == Work::State::Ready ? "Starts with your first move" : j.seconds ? clock(std::max(0.0f, static_cast<float>(j.seconds) - work_.time()) + 0.99f) : clock(work_.time());
    const float tw = font_->CalcTextSizeA(work_.state() == Work::State::Ready ? 13 : 20, 9999, 0, t.c_str()).x;
    if (work_.state() == Work::State::Ready) d->AddText(font_, 13, {x + w - 16 - tw, by + 20}, col(kQuiet), t.c_str());
    else d->AddText(font_, 20, {x + w - 16 - tw, y + 9}, j.seconds && static_cast<float>(j.seconds) - work_.time() < 10 ? col(kBad) : col(kInk), t.c_str());
    if (work_.ending() > 0) {
        d->AddText(font_, 15, {bx, by + 44}, col(kGood), ("Goal reached. Go on for another star, or wait " + std::to_string(static_cast<int>(work_.ending()) + 1) + " s").c_str());
        return;
    }
    if (work_.state() == Work::State::Settling) { d->AddText(font_, 15, {bx, by + 44}, col(kGood), "Waiting for the dust to settle"); return; }
    int i = 0;
    for (const Extra* e : {&j.second, &j.third}) {
        const float ex = bx + static_cast<float>(i++) * (bw * 0.5f);
        const bool ok = e->kind == Extra::More || e->kind == Extra::Score ? work_.meets(*e) : e->kind == Extra::Keep ? work_.meets(*e) : work_.reached() && work_.meets(*e);
        star(d, {ex + 7, by + 53}, 7, ok);
        const std::string s = describe(*e, j);
        const bool lost = !work_.meets(*e) && e->kind != Extra::More && e->kind != Extra::Score;       // too late for this one
        d->AddText(font_, s.size() > 27 ? 12.0f : 14.0f, {ex + 19, by + 45}, col(kInk, lost ? 0.35f : 0.8f), s.c_str());
    }
}

// The top of the Q picker during a job.
void App::drawJobPicker(float full) {
    const Job& j = *work_.job();
    ImGui::PushFont(font_, 22);
    ImGui::TextUnformatted(j.name);
    ImGui::PopFont();
    ImGui::TextColored(kQuiet, "%s", goalText(j).c_str());
    const bool ready = work_.reached();
    const float w = (full - (ready ? 16 : 8)) / (ready ? 3 : 2);
    if (ready) { if (choice("Finish now", true, {w, 0})) { work_.hand(); setMenu(false); } ImGui::SameLine(0, 8); }
    if (choice("Start again", false, {w, 0})) { startJob(j); return; }
    ImGui::SameLine(0, 8);
    if (choice("Leave this job", false, {w, 0})) { leaveJob(); setMenu(false); }
    ImGui::Dummy({0, 2});
}

// ---------------------------------------------------------------- the board

void App::drawBoard() {
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, sz, IM_COL32(4, 6, 9, 130));
    ImGui::SetNextWindowPos({sz.x * 0.5f, sz.y * 0.5f}, 0, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(940.0f, sz.x - 24), std::min(660.0f, sz.y - 24)});
    ImGui::Begin("board", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    const float full = ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(font_, 28);
    ImGui::TextUnformatted(career_.rank());
    ImGui::SameLine(ImGui::GetStyle().WindowPadding.x + full - ImGui::CalcTextSize(dollars(career_.money).c_str()).x);
    ImGui::TextColored(kGold, "%s", dollars(career_.money).c_str());
    ImGui::PopFont();
    ImGui::TextColored(kQuiet, "%d of %d stars", career_.stars(), static_cast<int>(jobs().size()) * 3);
    if (!kept_) { ImGui::SameLine(0, 16); ImGui::TextColored(kBad, "This browser does not let the game save. Your progress lasts until you close the page."); }
    const std::pair<Tab, const char*> tabs[] = {{Tab::Jobs, "Jobs"}, {Tab::Challenges, "Challenges"}, {Tab::Research, "Research"}, {Tab::Awards, "Awards"}};
    const float tab = (full - 24) / 4;
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {4, 10});
    for (int i = 0; i < 4; ++i) {
        if (i) ImGui::SameLine(0, 8);
        if (choice(tabs[i].second, boardTab_ == tabs[i].first, {tab, 0})) { boardTab_ = tabs[i].first; sure_ = false; }
    }
    ImGui::PopStyleVar();
    ImGui::Dummy({0, 2});

    if (boardTab_ == Tab::Jobs || boardTab_ == Tab::Challenges) {
        const bool challenge = boardTab_ == Tab::Challenges;
        const Job* shown = find(chosen_);
        if (!shown || shown->challenge != challenge) {               // the first one still to do
            shown = nullptr;
            for (const Job& j : jobs()) if (j.challenge == challenge && (!shown || (career_.best(shown->id) && career_.open(j) && !career_.best(j.id)))) shown = &j;
            chosen_ = shown->id;
        }
        ImGui::BeginChild("list", {full * 0.46f, -58});
        const float w = ImGui::GetContentRegionAvail().x - kGutter;
        for (const Job& j : jobs()) {
            if (j.challenge != challenge) continue;
            const bool open = career_.open(j), on = &j == shown;
            ImGui::PushID(j.id);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            if (on && scrollTo_) { ImGui::SetScrollHereY(0.5f); scrollTo_ = false; }
            if (choice("##row", on, {w, 44})) { chosen_ = j.id; shown = &j; }
            ImDrawList* d = ImGui::GetWindowDrawList();
            const ImU32 ink = on ? col({0.08f, 0.05f, 0.03f, 1}) : col(kInk, open ? 1 : 0.4f);
            d->AddText(font_, 17, {at.x + 14, at.y + 13}, ink, j.name);
            if (!open) {
                const std::string s = "at " + std::to_string(j.stars) + " stars";
                d->AddText(font_, 14, {at.x + w - 14 - font_->CalcTextSizeA(14, 9999, 0, s.c_str()).x, at.y + 15}, ink, s.c_str());
            } else {
                if (on) d->AddRectFilled({at.x + w - 82, at.y + 8}, {at.x + w - 8, at.y + 36}, IM_COL32(20, 14, 8, 200), 6);
                for (int i = 0; i < 3; ++i) star(d, {at.x + w - 66 + 21 * static_cast<float>(i), at.y + 22}, 8, i < career_.best(j.id));
            }
            ImGui::PopID();
        }
        ImGui::EndChild();
        ImGui::SameLine(0, 18);
        ImGui::BeginChild("job", {0, -58});
        const Job& j = *shown;
        const float right = ImGui::GetContentRegionAvail().x;
        ImGui::PushFont(font_, 26);
        ImGui::TextUnformatted(j.name);
        ImGui::PopFont();
        ImGui::PushTextWrapPos(right);
        ImGui::TextUnformatted(j.brief);
        ImGui::Dummy({0, 4});
        const bool contest = j.challenge && j.goal != Goal::Restore;
        const int best = career_.best(j.id);
        auto ask = [&](int i, const std::string& text) {
            const ImVec2 at = ImGui::GetCursorScreenPos();
            star(ImGui::GetWindowDrawList(), {at.x + 9, at.y + 9}, 8, best > i);
            ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 28);
            ImGui::TextUnformatted(text.c_str());
        };
        ask(0, goalText(j));
        const bool both = best < 3;                                   // the second and third star can be had in either order
        ask(1, describe(j.second, j) + (both && !contest ? "  (one more star)" : ""));
        ask(2, describe(j.third, j) + (both && !contest ? "  (one more star)" : ""));
        ImGui::Dummy({0, 4});
        const Kit k = career_.kit();
        std::string rules;
        if (j.charges) { const int n = j.charges == 1 ? 1 : std::min(j.charges + k.extraCharges, Breaker::kMaxCharges); char b[64]; std::snprintf(b, sizeof b, n == 1 ? "%d charge of %g kg. " : "%d charges of %g kg. ", n, static_cast<double>(k.charge)); rules += b; }
        if (j.seconds) rules += "Time limit: " + std::to_string(j.seconds) + " seconds. ";
        if (j.keep) rules += std::string("Fails when the ") + j.keep + " drops below " + std::to_string(j.keepShare) + "%. ";
        if (!rules.empty()) ImGui::TextUnformatted(rules.c_str());
        std::string tools;
        for (int i = 0; i < static_cast<int>(Tool::Count); ++i) if (j.tools & bit(static_cast<Tool>(i))) tools += (tools.empty() ? "Tools: " : ", ") + std::string(info(static_cast<Tool>(i)).name);
        ImGui::TextColored(kQuiet, "%s", tools.c_str());
        if (contest && career_.score(j.id)) ImGui::Text("Your best: %d%s", career_.score(j.id), unit(j).c_str());
        ImGui::TextColored(kGold, "%s", best ? ("Pays " + dollars(j.pay / 4) + " again, or more for a new star").c_str() : ("Pays " + dollars(j.pay) + ", and " + dollars(j.pay / 2) + " for each extra star").c_str());
        ImGui::Dummy({0, 6});
        const bool open = career_.open(j);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8, 13});
        ImGui::BeginDisabled(!open);
        const std::string start = open ? (work_.job() == &j && work_.active() ? "Start again   (Enter)" : "Start   (Enter)") : "Needs " + std::to_string(j.stars) + " stars. You have " + std::to_string(career_.stars());
        const bool go = choice(start.c_str(), open, {right, 0}) || (open && enter_);
        enter_ = false;
        ImGui::EndDisabled();
        ImGui::PopStyleVar();
        ImGui::TextColored(kQuiet, "Starting a job rebuilds the city and the district.");
        ImGui::PopTextWrapPos();
        ImGui::EndChild();
        if (go) { ImGui::End(); startJob(j); return; }
    } else if (boardTab_ == Tab::Research) {
        ImGui::BeginChild("research", {0, -58});
        const float w = ImGui::GetContentRegionAvail().x - kGutter;
        for (const Study& s : studies()) {
            ImGui::PushID(s.id);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImDrawList* d = ImGui::GetWindowDrawList();
            const bool known = career_.knows(s.id), locked = s.after && !career_.knows(s.after);
            d->AddRectFilled(at, {at.x + w, at.y + 56}, col(kField), 6);
            d->AddText(font_, 17, {at.x + 14, at.y + 8}, col(kInk, locked ? 0.5f : 1), s.name);
            std::string text = s.text;
            if (locked) for (const Study& a : studies()) if (std::string_view(a.id) == s.after) text += std::string(" Needs: ") + a.name + ".";
            d->AddText(font_, 14, {at.x + 14, at.y + 31}, col(kQuiet), text.c_str());
            ImGui::SetCursorScreenPos({at.x + w - 134, at.y + 9});
            if (known) { ImGui::Dummy({120, 38}); const ImVec2 t = ImGui::CalcTextSize("Done"); d->AddText(font_, 17, {at.x + w - 74 - t.x / 2, at.y + 19}, col(kGood), "Done"); }
            else {
                ImGui::BeginDisabled(!career_.canStudy(s));
                if (choice(dollars(s.cost).c_str(), career_.canStudy(s), {120, 38}) && career_.study(s.id)) { award("learn"); keep(); applyResearch(); }
                ImGui::EndDisabled();
            }
            ImGui::SetCursorScreenPos({at.x, at.y + 64});
            ImGui::Dummy({w, 0});
            ImGui::PopID();
        }
        ImGui::EndChild();
    } else {
        ImGui::BeginChild("awards", {0, -58});
        const float w = (ImGui::GetContentRegionAvail().x - kGutter - 10) / 2;
        int i = 0;
        for (const Award& a : awards()) {
            if (i++ % 2) ImGui::SameLine(0, 10);
            const ImVec2 at = ImGui::GetCursorScreenPos();
            ImDrawList* d = ImGui::GetWindowDrawList();
            const bool on = career_.has(a.id);
            d->AddRectFilled(at, {at.x + w, at.y + 54}, col(kField), 6);
            star(d, {at.x + 24, at.y + 27}, 11, on);
            d->AddText(font_, 17, {at.x + 48, at.y + 7}, col(kInk, on ? 1 : 0.7f), a.name);
            d->AddText(font_, 13, {at.x + 48, at.y + 30}, col(kQuiet), (std::string(a.text) + "   " + dollars(a.pay)).c_str());
            ImGui::Dummy({w, 54});
        }
        ImGui::Dummy({0, 6});
        if (!sure_) { if (choice("Start the career again", false, {260, 0})) sure_ = true; }
        else {
            ImGui::TextUnformatted("This deletes your stars, money, research and awards for good.");
            if (choice("Delete it all", false, {180, 0})) { leaveJob(); career_ = {}; toasts_.clear(); keep(); applyResearch(); chosen_ = "first"; sure_ = false; }
            ImGui::SameLine(0, 8);
            if (choice("Keep it", true, {180, 0})) sure_ = false;
        }
        ImGui::EndChild();
    }
    ImGui::Dummy({0, 2});
    if (choice(work_.active() ? "Back to the job" : "Back to free play", false, {full, 0})) setMenu(false);
    ImGui::End();
}

void App::drawResult() {
    const Job& j = *work_.job();
    const bool won = work_.state() == Work::State::Won;
    const ImVec2 sz = ImGui::GetIO().DisplaySize;
    ImGui::GetBackgroundDrawList()->AddRectFilled({0, 0}, sz, IM_COL32(4, 6, 9, 60));
    ImGui::SetNextWindowPos({sz.x * 0.5f, sz.y * 0.5f}, 0, {0.5f, 0.5f});
    ImGui::SetNextWindowSize({std::min(520.0f, sz.x - 24), 0});
    ImGui::Begin("result", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse);
    const float full = ImGui::GetContentRegionAvail().x;
    ImGui::PushFont(font_, 28);
    ImGui::TextColored(won ? kInk : kBad, "%s", won ? "Job done" : work_.why().c_str());
    ImGui::PopFont();
    ImGui::TextColored(kQuiet, "%s", j.name);
    ImGui::Dummy({0, 4});
    stars(result_.stars, 22);
    ImGui::Dummy({0, 4});
    auto line = [&](bool ok, const std::string& text) { ImGui::TextColored(ok ? kGood : kQuiet, "%s", ok ? "Yes" : "No"); ImGui::SameLine(52); ImGui::TextUnformatted(text.c_str()); };
    line(won, goalText(j));
    line(won && work_.meets(j.second), describe(j.second, j));
    line(won && work_.meets(j.third), describe(j.third, j));
    ImGui::Dummy({0, 2});
    std::string sum = "Reached " + std::to_string(work_.done()) + (work_.done() == 1 && j.goal == Goal::Count ? " part" : unit(j));
    if (j.goal != Goal::Throw) sum += "  in " + clock(work_.time());
    if (work_.charges()) sum += ",  " + std::to_string(work_.used()) + (work_.used() == 1 ? " charge" : " charges");
    ImGui::TextUnformatted(sum.c_str());
    if (result_.pay) { ImGui::PushFont(font_, 22); ImGui::TextColored(kGold, "+%s", dollars(result_.pay).c_str()); ImGui::PopFont(); }
    if (result_.better && won) { ImGui::SameLine(0, 14); ImGui::AlignTextToFramePadding(); ImGui::TextColored(kGood, "New best"); }
    ImGui::Dummy({0, 6});
    const float half = (full - 8) / 2;
    if (boardTime_ < kLate) enter_ = false;
    ImGui::BeginDisabled(boardTime_ < kLate);
    const Job* next = nextJob();
    ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, {8, 12});
    const bool first = !won || !next;                              // what Enter does
    const bool again = choice(first ? "Try again   (Enter)" : "Try again", first, {half, 0}) || (first && enter_);
    ImGui::SameLine(0, 8);
    const bool on = next ? choice((std::string("Next: ") + next->name + (won ? "   (Enter)" : "")).c_str(), won, {half, 0}) || (won && enter_) : false;
    enter_ = false;
    if (!next) ImGui::Dummy({half, 1});
    const bool board = choice("Job board", false, {half, 0});
    ImGui::SameLine(0, 8);
    const bool stay = choice("Look around, free play", false, {half, 0});
    ImGui::PopStyleVar();
    ImGui::EndDisabled();
    ImGui::End();
    if (again) startJob(j);
    else if (on) startJob(*next);
    else if (board) { work_.leave(); boardTab_ = j.challenge ? Tab::Challenges : Tab::Jobs; openBoard(Board::List); }
    else if (stay) { work_.leave(); setMenu(false); }
}
} // namespace fr
