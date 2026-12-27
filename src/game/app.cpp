#include "game/keys.h"
#include "physics/land.h"
#include "game/meadow.h"
#include "game/app.h"
#include "physics/climate.h"
#include "game/look.h"
#include "render/airframe.h"
#include "render/cells.h"
#include "render/carbody.h"
#include "platform/web.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <emscripten.h>
#include <glm/gtx/quaternion.hpp>
#include <imgui.h>
#include <imgui_impl_opengl3.h>
#include <sstream>

namespace fr {

App::App() {
    load();
    career_.read(web::load("fracture-career"));
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().LogFilename = nullptr;
    ImGui::GetIO().ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    styleUi();
    renderer_ = std::make_unique<Renderer>(user_.gfx);
    ImGui_ImplOpenGL3_Init("#version 300 es");
    user_.gfx.msaa = std::min(user_.gfx.msaa, renderer_->maxMsaa());

    physics_ = std::make_unique<Physics>();
    player_ = std::make_unique<Player>(*physics_);
    destruction_ = std::make_unique<Destruction>(*physics_);
    grabber_ = std::make_unique<Grabber>(*physics_);
    breaker_ = std::make_unique<Breaker>(*physics_, *destruction_);
    district_ = std::make_unique<District>(*physics_, *destruction_);
    builder_ = std::make_unique<Builder>(*physics_, *destruction_);
    mender_ = std::make_unique<Mender>(*physics_, *destruction_);
    fire_ = std::make_unique<Fire>(*physics_, *destruction_);
    garage_ = std::make_unique<Garage>(*physics_, *destruction_);
    water_ = std::make_unique<Water>(*physics_, *fire_);
    garage_->water = water_.get();
    slides_ = std::make_unique<Slides>(*physics_, *destruction_);
    digging_ = std::make_unique<Digging>(*physics_, *destruction_);
    pits_ = std::make_unique<dig::Pits>(digging_->ground());
    slides_->fire = fire_.get();
    slides_->sky = disasters_.get();
    water_->flows = {&slides_->lake, &slides_->bay};
    weather_ = std::make_unique<Weather>(*physics_, *destruction_, *fire_);
    disasters_ = std::make_unique<Disasters>(*physics_, *destruction_, *fire_);
    weather_->changes = user_.weatherChanges;
    weather_->set(static_cast<WeatherKind>(user_.weather), true);
    arsenal_ = std::make_unique<Arsenal>(*physics_, *destruction_, *fire_);
    for (size_t i = 0; i < toolSets().size(); ++i) lastOf_[i] = toolSets()[i].tools[0];
    sound_.log = effects_.log = &recorder_.cues;
    arm();
    reset();
    message_.clear();
    messageTime_ = 0;
}

void App::load() {
    std::istringstream f(web::load("fracture-settings"));
    std::string key;
    float v = 0;
    while (f >> key >> v) {
        GraphicsSettings& g = user_.gfx;
        if (key == "msaa") g.msaa = v >= 4 ? 4 : v >= 2 ? 2 : 1;
        else if (key == "shadow_size") g.shadowSize = v >= 2048 ? 2048 : 1024;
        else if (key == "grass") g.grass = v > 0;
        else if (key == "ambient_occlusion") g.ambientOcclusion = v > 0;
        else if (key == "fine") g.fine = v > 0;
        else if (key == "bloom") g.bloom = std::clamp(v, 0.0f, 0.4f);
        else if (key == "render_scale") g.renderScale = std::clamp(v, 0.4f, 1.0f);
        else if (key == "brightness") g.brightness = std::clamp(v, 0.4f, 2.0f);
        else if (key == "auto_scale") user_.autoScale = v > 0;
        else if (key == "debris") user_.debris = std::clamp(static_cast<int>(v), 100, 1200);
        else if (key == "fov") user_.fov = std::clamp(v, 55.0f, 110.0f);
        else if (key == "sensitivity") user_.sensitivity = std::clamp(v, 0.1f, 4.0f);
        else if (key == "show_stats") user_.showStats = v > 0;
        else if (key == "show_map") user_.showMap = v > 0;
        else if (key == "volume") user_.volume = std::clamp(v, 0.0f, 1.0f);
        else if (key == "muted") user_.muted = v > 0;
        else if (key == "weather") user_.weather = std::clamp(static_cast<int>(v), 0, static_cast<int>(WeatherKind::Count) - 1);
        else if (key == "weather_changes") user_.weatherChanges = v > 0;
        else if (key == "invert_y") user_.invertY = v > 0;
    }
    keys::load(web::load("fracture-keys"));
    web::keysChanged(keys::walking(), keys::labels());
}
void App::save() const {
    std::ostringstream f;
    const GraphicsSettings& g = user_.gfx;
    f << "msaa " << g.msaa << "\nshadow_size " << g.shadowSize << "\nambient_occlusion " << g.ambientOcclusion << "\nfine " << g.fine << "\ngrass " << g.grass << "\nbloom " << g.bloom
      << "\nrender_scale " << g.renderScale << "\nbrightness " << g.brightness << "\nauto_scale " << user_.autoScale << "\ndebris " << user_.debris << "\nfov " << user_.fov
      << "\nsensitivity " << user_.sensitivity << "\nshow_stats " << user_.showStats << "\nshow_map " << user_.showMap << "\nvolume " << user_.volume << "\nmuted " << user_.muted << "\nweather " << user_.weather << "\nweather_changes " << user_.weatherChanges << "\ninvert_y " << user_.invertY << "\n";
    web::store("fracture-settings", f.str());
}

void App::start() {
    started_ = true;
    sound_.start();
    if (std::exchange(atHome_, false)) setMenu(false);
}
void App::openFromHome(Door to) {
    started_ = true;
    sound_.start();
    atHome_ = fromHome_ = false;
    if (to == Door::Map) openMap(); else if (to == Door::Recordings) openGallery(); else openBoard(Board::List);
    fromHome_ = true;
}
// The world stays as it is, paused behind the home page. A challenge ends, since nobody is playing it.
void App::goHome() {
    fromHome_ = false;
    if (show_) closeReplay();
    leaveChallenge();
    setMenu(true);
    quick_ = map_ = false;
    board_ = Board::None;
    started_ = false;
    atHome_ = true;
    web::home();
}
void App::setMenu(bool open) {
    if (!open && fromHome_) { goHome(); return; }                         // closed without choosing anything
    if (open && show_) closeReplay();
    user_.weather = static_cast<int>(weather_->kind());
    user_.weatherChanges = weather_->changes;
    if (menu_ && !open) save();
    menu_ = open;
    if (!open) { if (board_ == Board::Result) work_.leave(); quick_ = map_ = false; board_ = Board::None; }
    releaseKeys();
    web::captureMouse(!open);
}
void App::say(std::string text) { message_ = keys::word(text); messageTime_ = 2.6f; }

void App::reset() {
    grabber_->forget();
    garage_->clear();
    boardSoon_ = kNoObject;
    parkedCars_ = 0;
    if (player_->riding()) { player_->dismount(); player_->setView(onFootView_); }
    breaker_->clear();
    arsenal_->clear();
    fire_->clear();
    disasters_->clear();
    destruction_->takeBlasts();
    effects_.clear();
    district_->build();
    outlines_ = outlinesOf(*destruction_);
    renderer_->field(meadow(physics_->objects()), kMeadow.x, kMeadow.y);
    water_->clear();
    for (const Water::Pool& w : district_->pools()) water_->add(w);
    slides_->reset(district_->dam());
    digging_->reset(district_->pools());
    const District::Place& p = district_->places()[0];
    player_->teleport(p.at, p.yaw, 0.04f);
    near_ = -1;
    recount_ = 0;
    lowest_.clear();
    losses_.clear();
    pumps_.clear();
    gatehouse_ = cars_ = -1;
    const auto& objects = physics_->objects();
    for (ObjectId i = 0; i < objects.size(); ++i) if (objects[i].alive && std::string_view(objects[i].desc.name) == "Petrol pump") pumps_.push_back(i);
    for (size_t i = 0; i < destruction_->sites().size(); ++i) {
        if (destruction_->sites()[i].name == "Old gatehouse") gatehouse_ = static_cast<int>(i);
        if (destruction_->sites()[i].name == "Cars") cars_ = static_cast<int>(i);
    }
    parkVehicles();
    hush();
    say("Everything rebuilt");
}

// Counts what is left of each building, and finds the one the player is at. A few times a second is enough.
void App::count() {
    if (--recount_ > 0) return;
    recount_ = 20;
    const auto& sites = destruction_->sites();
    whole_.resize(sites.size());
    const std::vector<int> gone = destruction_->missing();
    for (size_t i = 0; i < sites.size(); ++i) whole_[i] = sites[i].planned - gone[i];
    watch();
    const auto hit = pick(*physics_, aim(1), 40);
    near_ = hit ? destruction_->siteOf(hit->object) : -1;
    if (near_ < 0 && hit) near_ = destruction_->siteNear(hit->point, 3);
    if (near_ < 0) near_ = destruction_->siteNear(player_->feet(1), 9);
    if (near_ >= 0 && sites[static_cast<size_t>(near_)].small) near_ = -1;
}

glm::vec3 App::sunAt(float hour) {
    const float a = (hour - 12.0f) / 24.0f * 6.2831853f;                 // 0 at noon
    const glm::vec3 d(std::sin(-a), std::cos(a), 0);                      // rises in the +x east
    const float lean = 0.62f;                                             // about 45 degrees north
    return glm::normalize(glm::vec3(d.x, d.y * std::cos(lean) + 0.06f, d.y * std::sin(lean) + 0.18f));
}

Grabber::Aim App::aim(float alpha) const {
    const Camera c = player_->gaze(alpha);
    return {c.pos, c.forward, player_->eye(alpha)};
}

// ---------------------------------------------------------------- keyboard, trackpad and mouse

void App::releaseKeys() { down_.clear(); tapped_.clear(); }

void App::onKey(const std::string& pressed, bool down) {
    if (menu_ && down && chooseKey(pressed)) return;
    const std::string k = keys::usual(pressed);                           // see game/keys.h
    if (menu_ && down) { if (board_ != Board::None) boardKey(pressed); if (map_) mapKey(pressed); }
    if ((menu_ && board_ == Board::None && !map_) || !down) {                                                 // the menu works from the keyboard too
        const std::pair<const char*, ImGuiKey> nav[] = {{"ArrowUp", ImGuiKey_UpArrow}, {"ArrowDown", ImGuiKey_DownArrow}, {"ArrowLeft", ImGuiKey_LeftArrow},
                                                        {"ArrowRight", ImGuiKey_RightArrow}, {"Enter", ImGuiKey_Enter}, {"Space", ImGuiKey_Space}};
        for (auto& [name, key] : nav) if (pressed == name) ImGui::GetIO().AddKeyEvent(key, down);
    }
    if (k.empty()) return;                                                // a key that was given up for another one
    const bool ctrl = k.starts_with("Control");
    if (!down) {
        if (ctrl && down_.count(k) && ImGui::GetTime() - duckedAt_ > 0.35) ducked_ = false;           // it was held, so letting go stands up
        down_.erase(k);
        return;
    }
    if (!down_.insert(k).second) return;                                  // already down: the keyboard is repeating
    tapped_.insert(k);                                                    // so that a tap shorter than a frame still counts
    if (k == "Tab" || k == "Escape") next_.menu = true;
    if (k == "KeyM") next_.map = true;
    if (k == "KeyQ") next_.picker = true;
    if (k == "KeyJ") next_.board = true;
    if (k == "KeyY") next_.replay = true;
    if (k.size() == 6 && k.starts_with("Digit") && k[5] >= '1' && k[5] <= '6') next_.toolKey = k[5] - '1';
    if (k == "KeyH" || k == "F3") next_.stats = true;
    if (menu_) return;
    if (ctrl) { ducked_ = !ducked_; duckedAt_ = ImGui::GetTime(); }       // a tap is enough: Ctrl held with W would close the tab
    if (k == "Space" || k.starts_with("Shift")) ducked_ = false;
    if (k == "KeyE") next_.grab = true;
    if (k == "KeyF") next_.throwIt = true;
    if (k == "KeyR") next_.turn = true;
    if (k == "KeyB") next_.detonate = true;
    if (k == "KeyC") next_.view = true;
    if (k == "KeyZ") next_.spawn = true;
    if (k == "KeyX") next_.remove = true;
    if (k == "KeyT") next_.slow = true;
    if (k == "BracketLeft") next_.shape -= 1;
    if (k == "BracketRight") next_.shape += 1;
}
void App::onLook(float dx, float dy) {
    if (!menu_) next_.look += glm::vec2(-dx, (user_.invertY ? 1.0f : -1.0f) * dy) * 0.0021f * user_.sensitivity;
}
void App::onPoint(float x, float y) { point_ = {x, y}; ImGui::GetIO().AddMousePosEvent(x, y); }
void App::onButton(int b, bool down) {
    if (menu_) { ImGui::GetIO().AddMouseButtonEvent(b, down); return; }
    if (!down) { if (b == 0) down_.erase("Mouse"); return; }
    if (b == 0) { next_.throwIt = true; down_.insert("Mouse"); }
    if (b == 1) next_.grab = true;
}
void App::onWheel(float n) {
    if (menu_) { ImGui::GetIO().AddMouseWheelEvent(0, n); return; }
    wheel_ += n;                                                          // a trackpad sends many small pushes
    const float whole = std::trunc(wheel_);
    next_.wheel += whole;
    wheel_ -= whole;
}

Input App::readInput(float dt) {
    Input in = std::exchange(next_, {});
    const std::set<std::string> tapped = std::exchange(tapped_, {});
    if (menu_) return in;
    auto on = [&](const char* k) { return down_.count(k) || tapped.count(k); };
    auto held = [&](const char* k) { return on(k) ? 1.0f : 0.0f; };
    in.move.move = {held("KeyD") - held("KeyA"), held("KeyW") - held("KeyS")};
    in.move.sprint = on("ShiftLeft") || on("ShiftRight");
    if (show_ || garage_->driven()) ducked_ = false;                 // in a replay and at the wheel only a held key counts
    in.move.crouch = ducked_ || on("KeyV") || on("ControlLeft") || on("ControlRight");
    in.move.jump = on("Space");
    in.rotateHeld = on("KeyR");
    in.use = on("KeyF") || on("Mouse");
    // G sits next to F, so rebuilding everything takes a long press.
    const float before = resetTime_;
    resetTime_ = down_.count("KeyG") && !show_ ? resetTime_ + dt : 0;
    in.reset = before < kResetHold && resetTime_ >= kResetHold;
    if (resetTime_ > 0 && resetTime_ < kResetHold) say(work_.active() ? "Keep holding {G} to start the challenge again" : "Keep holding {G} to rebuild everything");
    // Arrow keys look around, for playing without a mouse. They speed up while held.
    const glm::vec2 turn(held("ArrowLeft") - held("ArrowRight"), (held("ArrowUp") - held("ArrowDown")) * 0.75f);
    turnTime_ = turn == glm::vec2(0) ? 0 : turnTime_ + dt;
    in.look += turn * dt * std::min(2.3f, 0.7f + turnTime_ * 3.0f) * user_.sensitivity;
    // Without pointer capture the pointer can reach the edge of the page. Resting there keeps turning.
    if (!web::mouseCaptured() && point_.x >= 0) {
        const ImVec2 s = ImGui::GetIO().DisplaySize;
        const float edge = std::max(30.0f, s.x * 0.05f);
        in.look.x += (std::max(0.0f, edge - point_.x) - std::max(0.0f, point_.x - s.x + edge)) / edge * 1.8f * dt;
    }
    return in;
}

void App::take(Tool t) {
    tool_ = t;
    lastOf_[static_cast<size_t>(setOf(t))] = t;
    say(info(t).name);
}
bool App::takeSet(int set) {
    const auto& tools = toolSets()[static_cast<size_t>(set)].tools;
    const int n = static_cast<int>(tools.size());
    int at = 0;
    const bool here = setOf(tool_) == set;
    for (int i = 0; i < n; ++i) if (tools[static_cast<size_t>(i)] == (here ? tool_ : lastOf_[static_cast<size_t>(set)])) at = i + here;
    for (int i = 0; i < n; ++i)
        if (const Tool t = tools[static_cast<size_t>((at + i) % n)]; work_.allows(t)) { take(t); return true; }
    say(std::string("No tool from ") + toolSets()[static_cast<size_t>(set)].name + " in this challenge");
    return false;
}

// F or a click, with nothing in the hands.
void App::useTool(const Grabber::Aim& now) {
    if (!work_.allows(tool_)) { say("Not in this challenge. {Q} shows what you can use"); return; }
    acted_ = tool_ != Tool::Hands && tool_ != Tool::Scanner;
    switch (tool_) {
    case Tool::Hands: grabber_->grab(now, player_->yaw()); break;
    case Tool::Gravity:
        if (!grabber_->grab(now, player_->yaw(), true)) if (const int n = grabber_->pulse(now)) say("Pushed " + std::to_string(n) + (n == 1 ? " object" : " objects"));
        break;
    case Tool::Charges:
        breaker_->press(tool_, now);
        acted_ = breaker_->placed() > 0;
        if (work_.active() && breaker_->placed() >= work_.charges() && breaker_->charges().empty()) say("No charges left");
        else say(std::to_string(breaker_->charges().size()) + (work_.active() ? " placed, " + std::to_string(work_.charges() - breaker_->placed()) + " left.  {R}  sets them off" : " of " + std::to_string(Breaker::kMaxCharges) + " charges placed.  {R}  sets them off"));
        break;
    case Tool::Build: {
        const auto g = builder_->ghost(now, static_cast<MaterialId>(mat_), player_->feet(1));
        if (!g) say("Point at the ground or at a building");
        else if (g->problem) say(g->problem);
        else if (builder_->place(*g) == kNoObject) say("No room for more objects");
        else if (++built_ == 10) award("build");
        recount_ = 0;
        break;
    }
    case Tool::Hammer: case Tool::Cutter: case Tool::Repair: case Tool::Scanner: breaker_->press(tool_, now); break;
    default: if (const std::string s = arsenal_->press(tool_, now); !s.empty()) say(s);                                 // the rest work while the key is held
    }
}

void App::frame(float dt, const Input& in) {
    if (show_) { clock_ += dt; replay(dt, in); return; }
    if (in.replay && !menu_) { openReplay(justTaped_ && !recorder_.tapes().empty() ? static_cast<int>(recorder_.tapes().size()) - 1 : clock_ < freshBest_ ? kBest : kLast); if (show_) return replay(0, {}); }
    if (in.menu) { quick_ = false; setMenu(!menu_); }
    if (in.map) { if (map_) setMenu(false); else openMap(); }
    if (in.board && (!menu_ || board_ != Board::None)) { if (menu_) setMenu(false); else openBoard(Board::List); }
    if (in.picker && (!menu_ || quick_)) { quick_ = true; setMenu(!menu_); }
    const bool riding = garage_->driven();
    if (in.toolKey >= 0 && !riding && (!menu_ || quick_) && takeSet(in.toolKey) && menu_) setMenu(false);
    const float live = menu_ ? 0 : dt;                       // the world stands still while anything is open over it
    clock_ += live;
    if (in.stats) user_.showStats = !user_.showStats;
    if (in.reset) { if (work_.active()) startChallenge(*work_.challenge()); else reset(); }
    if (in.view) player_->nextView();
    if (in.slow) { slow_ = !slow_; say(slow_ ? "Slow motion on" : "Slow motion off"); }

    const bool holding = grabber_->held() != kNoObject;
    if (in.rotateHeld && holding) grabber_->rotate(in.look.x * 1.6f, in.look.y * 1.6f, glm::inverse(glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0))) * player_->gaze(1).rot);
    else player_->look(in.look.x, in.look.y);
    // Scrolling moves a held object nearer or further, and otherwise changes the tool. A trackpad keeps sending pushes
    // after the fingers have left it, so the tool changes at most a few times a second.
    if (in.wheel != 0 && !holding && !riding && clock_ >= nextScroll_) {
        // Through the set in hand. The number keys and Q reach the others.
        const auto& set = toolSets()[static_cast<size_t>(setOf(tool_))].tools;
        const int n = static_cast<int>(set.size());
        int i = static_cast<int>(std::find(set.begin(), set.end(), tool_) - set.begin());
        do i = (i + (in.wheel < 0 ? 1 : n - 1)) % n;
        while (!work_.allows(set[static_cast<size_t>(i)]));
        take(set[static_cast<size_t>(i)]);
        nextScroll_ = clock_ + 0.22f;
    }
    if (holding && (in.wheel != 0 || in.shape != 0)) grabber_->scroll(in.wheel + static_cast<float>(in.shape));
    else if (const int next = in.shape; next != 0) {
        if (tool_ == Tool::Build) {
            builder_->piece = ((builder_->piece + next) % Builder::Count + Builder::Count) % Builder::Count;
            say(std::string(material(static_cast<MaterialId>(mat_)).name) + " " + Builder::kNames[builder_->piece]);
        } else {
            const int n = static_cast<int>(spawnCatalogue().size());
            item_ = ((item_ + next) % n + n) % n;
            say(objectName(describe(item_, static_cast<MaterialId>(mat_), scale_)));
        }
    }
    const Grabber::Aim now = aim(alpha_);
    if (riding) driveInput(in, dt);
    else if (in.throwIt) {
        if (holding) { if (grabber_->byGun()) work_.threw(grabber_->held(), player_->feet(1)); grabber_->throwObject(now.dir); acted_ = true; }
        else useTool(now);
    }
    // R turns what is in hand. With nothing to turn it sets off the charges, like B.
    const bool turning = !riding && in.turn && !holding && tool_ == Tool::Build;
    if (turning) builder_->turned = !builder_->turned;
    bool fuse = !riding && in.turn && !holding && !turning;
    if (fuse && tool_ == Tool::Winch) {
        fuse = false;
        say(arsenal_->cables().empty() ? "Stretch a cable first: click two spots" : arsenal_->reel() ? "Reeling in" : "Winches stopped");
    } else if (fuse && (tool_ == Tool::Booster || (tool_ != Tool::Charges && breaker_->charges().empty() && !arsenal_->boosters().empty()))) {
        fuse = false;
        const int n = arsenal_->ignite();
        say(n ? std::to_string(n) + (n == 1 ? " booster burning" : " boosters burning") : "No booster is waiting. Click to stick one on");
    }
    const bool fire = in.detonate || (fuse && (tool_ == Tool::Charges || !breaker_->charges().empty()));
    if (fire && breaker_->detonate() == 0) say("No charges placed. Take the charges with {Q}, then click to place one");
    if (in.grab && !riding) {
        const auto near = pick(*physics_, now, 3.4f);
        if (holding) grabber_->release();
        else if (near && district_->hint(near->object)) { if (district_->isCrane(near->object)) { sinceCrane_ = 0; acted_ = true; } say(district_->use(near->object)); if (const auto to = district_->takeRide()) player_->teleport(*to, 0, 0); }
        else if (const ObjectId car = ownVehicle(now); car != kNoObject) board(car);
        else grabber_->grab(now, player_->yaw());
    }
    if (riding) {}
    else if ((in.spawn || in.remove) && work_.active()) say(in.spawn ? "Nothing to spawn in a challenge" : "Nothing can be deleted in a challenge");
    else if (in.spawn && spawnAt(*physics_, item_, static_cast<MaterialId>(mat_), scale_, now.eye, now.dir, player_->yaw()) == kNoObject) say("No room for more objects");
    if (riding) {}
    else if (in.remove && !work_.active() && tool_ == Tool::Winch && (!arsenal_->cables().empty() || arsenal_->first())) { arsenal_->dropCables(); say("Cables taken away"); }
    else if (in.remove && !work_.active() && tool_ == Tool::Booster && !arsenal_->boosters().empty()) { arsenal_->dropBoosters(); say("Boosters taken away"); }
    else if (in.remove && !work_.active()) {
        if (auto hit = grabber_->look(now)) { if (hit->object == grabber_->held()) grabber_->forget(); std::erase(pumps_, hit->object); destruction_->erase(hit->object); }
        else if (auto part = pick(*physics_, now, 5.5f); part && destruction_->siteOf(part->object) >= 0) { std::erase(pumps_, part->object); destruction_->erase(part->object); }
    }

    // Physics runs in fixed steps. The leftover time decides how far to blend between the last two.
    PhysicsSettings want = phys_;
    if (slow_) want.timeScale *= 0.2f;
    if (!(want == physics_->settings())) physics_->apply(want);
    bank_ += live * want.timeScale;
    const double t0 = emscripten_get_now();
    int steps = 0;
    while (live > 0 && bank_ >= Physics::kStep && steps < 3) {
        player_->water = water_->level(player_->feet(1));
        if (!garage_->driven()) player_->step(in.move);
        if (messageTime_ <= 0 && glm::length(land::homeward({player_->feet(1).x, player_->feet(1).z})) > 0.35f) say("Nothing but open country out here. {M} takes you anywhere");
        garage_->step();
        garage_->input.swing = false;
        grabber_->step(aim(1), player_->yaw());
        if (!riding) arsenal_->setAim(player_->eye(1) + player_->gaze(1).rot * glm::vec3(0.30f, -0.26f, -0.9f));
        arsenal_->step(holding || menu_ || riding ? Tool::Hands : tool_, aim(1), in.use && !menu_);
        breaker_->step(holding || riding ? Tool::Hands : tool_, aim(1), in.use && !menu_);
        const bool mending = tool_ == Tool::Repair && !holding && !riding && in.use && !menu_;
        acted_ |= !menu_ && ((mending && mender_->beam()) || (in.use && tool_ == Tool::Cutter && breaker_->cutting() > 0));
        if (mender_->step(aim(1), mending) == Mender::Result::Done) {
            const auto s = static_cast<size_t>(mender_->site());
            if (s < lowest_.size()) { if (!destruction_->sites()[s].small && !(work_.challenge() && work_.challenge()->goal == Goal::Restore) && lowest_[s] * 10 < destruction_->sites()[s].planned * 6) award("whole"); lowest_[s] = destruction_->sites()[s].planned; }
            say(destruction_->sites()[static_cast<size_t>(mender_->site())].name + " is whole again");
        }
        district_->step();
        weather_->calm = work_.active();                                  // in a challenge only the player's own work counts
        weather_->step(player_->feet(1));
        disasters_->step();
        player_->wind = disasters_->wind(player_->feet(1) + glm::vec3(0, 1, 0));
        garage_->road = weather_->grip();
        district_->wind(weather_->now().wind * weather_->force);
        slides_->step();
        feelLava();
        player_->stream = water_->stream(player_->feet(1));
        water_->step();
        physics_->step();
        destruction_->step();
        seat();
        fire_->step();
        recorder_.step(*physics_, *destruction_, *fire_, *garage_, *disasters_, walker(), slides_.get());
        work_.fly(*physics_);
        if (!menu_) workTime_ += Physics::kStep;
        sinceCrane_ += Physics::kStep;
        bank_ -= Physics::kStep;
        ++steps;
        if (emscripten_get_now() - t0 > 11) break;                        // a big collapse runs in slight slow motion rather than in jerks
    }
    bank_ = std::min(bank_, Physics::kStep);                                            // too slow to keep up: drop time, do not spiral
    if (steps) physMs_ += (static_cast<float>(emscripten_get_now() - t0) - physMs_) * 0.1f;
    alpha_ = std::clamp(bank_ / Physics::kStep, 0.0f, 1.0f);
    player_->update(live);
    count();
    workOn(dt);
    ghost_ = tool_ == Tool::Build && !holding && !garage_->driven() && !menu_ ? builder_->ghost(aim(alpha_), static_cast<MaterialId>(mat_), player_->feet(1)) : std::nullopt;
    destruction_->maxDebris = user_.debris;
    for (const Puff& p : destruction_->takePuffs()) effects_.add(p);
    for (const auto& b : destruction_->takeBlasts()) {
        if (b.fuel && !work_.active()) fire_->heatAround(b.at, 3.2f, 1.6f);        // in a challenge only the player's own work counts
        heardBlasts_.push_back(b);
        const bool room = !digging_->full();
        if (slides_->rockAt({b.at.x, b.at.z}) < 0.3f) digging_->blast(b.at, b.kg * b.dig);      // fresh rock is too hard for craters
        if (room && digging_->full()) say("The ground is full of craters. Hold {G} to get new ground");
        shake_ = std::min(1.0f, shake_ + 1.6f * std::cbrt(b.kg) / (4 + glm::distance(b.at, player_->eye(1))));
    }
    shake_ = std::max(0.0f, shake_ - live * 1.8f);
    if (recorder_.takeNews() && !work_.active()) { freshBest_ = clock_ + 20; if (!recorder_.taping()) say("Press {Y} to watch all of that again"); }
    if (recorder_.takeFull()) { justTaped_ = true; say("The recording is full. It is kept: press {Y} to watch it"); }
    explore(live);
    showFire(live);
    showDisasters(live * want.timeScale);
    showSlides(live * want.timeScale);
    showDriving(live * want.timeScale);
    if (auto s = breaker_->spark(); s && live > 0) effects_.spark(*s);
    effects_.step(live * want.timeScale, want.gravity);
    if (started_ && !frozen_ && !menu_) hear(dt);
    else if (menu_) { sound_.volume = user_.volume; sound_.muted = user_.muted; sound_.listen(player_->eye(1), {1, 0, 0}, 1); sound_.flush(); }      // everything that hums falls silent
    if (dayCycle_) hour_ += live * want.timeScale / 60.0f;                  // one game hour a minute
    if (hour_ >= 24) hour_ -= 24;

    layWater();
    layPits();
    const Canvas page = beginPage(dt);
    if (started_) drawHud(dt);
    drawFlash(disasters_->clouds(), player_->eye(1));
    spots().clear();
    if (menu_ && !atHome_) drawMenu();
    ImGui::Render();
    if (menu_ && map_) {                                                  // it covers the world, so the graphics chip draws the map's pictures instead
        mapPictures();
        renderer_->page(static_cast<int>(static_cast<float>(page.w) * page.pixels), static_cast<int>(static_cast<float>(page.h) * page.pixels));
        return;
    }
    saveStep();
    items_.clear();
    dust_.clear();
    collect(items_, alpha_);
    const Garage::Vehicle* flown = garage_->driven();
    rush_ += ((flown && flown->model->burn > 0 ? glm::smoothstep(flown->model->topSpeed, flown->model->burn, flown->cruise) : 0.0f) - rush_) * 0.08f;
    Camera cam = player_->camera(alpha_, glm::radians(user_.fov) * 0.72f * (1 + 0.22f * rush_));      // the view widens when a jet goes really fast
    if (shake_ > 0) cam.pos += cam.rot * glm::vec3(std::sin(clock_ * 71), std::sin(clock_ * 57 + 1), 0) * 0.07f * std::min(1.4f, shake_ * shake_);
    drawDisasters(items_, dust_, {disasters_->tornado(), disasters_->meteors(), disasters_->nukes(), disasters_->clouds(), disasters_->scars()}, clock_, player_->eye(1));
    drawPlume(items_, dust_, slides_->eruptAge(), clock_);
    if (!menu_ && garage_->driven()) drawAim(items_);
    drawJets(dust_, garage_->vehicles(), physics_->objects(), cam.pos, alpha_, clock_);
    effects_.collect(items_, dust_, cam.pos);                             // sorts all the dust
    if (!menu_ && started_ && !garage_->driven()) drawTool(items_, cam);
    drawBolts(items_);
    drawFinds(items_);
    paint(cam, page, gloom_);
}

App::Canvas App::beginPage(float dt) {
    int w = 0, h = 0;
    float pixels = 1;
    web::canvasSize(w, h, pixels);
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = {static_cast<float>(std::max(w, 1)), static_cast<float>(std::max(h, 1))};
    io.DisplayFramebufferScale = {pixels, pixels};
    io.DeltaTime = std::max(dt, 1e-4f);
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    return {w, h, pixels};
}

void App::paint(const Camera& cam, const Canvas& page, float gloom) {
    GraphicsSettings g = user_.gfx;
    if (user_.autoScale) g.renderScale = std::max(0.4f, g.renderScale * autoShare_);
    renderer_->apply(g);
    Weather::State sky = weather_->here(cam.pos);
    sky.cover = std::max(sky.cover, gloom);
    sky.dark = std::max(sky.dark, 0.70f * gloom);
    const glm::vec3 blows = weather_->wind(cam.pos);
    renderer_->draw({cam.pos, cam.rot, cam.fovY, sunDirection(), clock_, {sky.cover, sky.dark, sky.fog, sky.rain, sky.snow, sky.wet, sky.white, weather_->flash(), blows, climate::dust(cam.pos)}}, items_, dust_, static_cast<int>(static_cast<float>(page.w) * page.pixels), static_cast<int>(static_cast<float>(page.h) * page.pixels));
}

// Lowers the drawing size a little when the picture is not smooth, and raises it again when there is room.
void App::adapt() {
    if (!user_.autoScale) { autoShare_ = 1; return; }
    smooth_ = fps_ < 38 ? std::min(smooth_, 0) - 1 : fps_ > 56 ? std::max(smooth_, 0) + 1 : 0;
    if (smooth_ <= -2 && autoShare_ > 0.55f) { autoShare_ *= 0.85f; smooth_ = 0; roof_ = std::max(autoShare_, 0.55f); calm_ = 0; }
    if (smooth_ >= 8 && autoShare_ < 1 && (autoShare_ * 1.1f <= roof_ + 0.01f || ++calm_ > 20)) { autoShare_ = std::min(1.0f, autoShare_ * 1.1f); smooth_ = 0; calm_ = 0; }
}

void App::tick() {
    if (loading_) {
        const float done = renderer_->prepare();
        web::progress(std::min(done, 0.99f));
        if (done < 1) return;
        loading_ = false;
        last_ = emscripten_get_now();
        frame(1.0f / 60.0f, {});
        web::progress(1);
        return;
    }
    const double t = emscripten_get_now();
    const float dt = std::clamp(static_cast<float>(t - last_) * 0.001f, 0.0f, 0.25f);
    last_ = t;
    if (frozen_) { frame(0, {}); return; }
    frameTimes_.push_back(dt);
    float sum = 0;
    for (float f : frameTimes_) sum += f;
    if (sum > 0.5f) {
        fps_ = static_cast<float>(frameTimes_.size()) / sum;
        worst_ = *std::max_element(frameTimes_.begin(), frameTimes_.end()) * 1000.0f;
        frameTimes_.clear();
        adapt();
    }
    messageTime_ = std::max(0.0f, messageTime_ - dt);
    frame(dt, readInput(dt));
}

constexpr float kCaveLamps = 1.25f;                                      // and in the halls below the rock
constexpr float kLamps = 1.7f;                                           // light in the rooms of the towers
static MeshId meshFor(ShapeKind k) {
    switch (k) {
    case ShapeKind::Box: return MeshId::Box;
    case ShapeKind::Sphere: return MeshId::Sphere;
    case ShapeKind::Cylinder: return MeshId::Cylinder;
    case ShapeKind::Barrel: return MeshId::Barrel;
    case ShapeKind::Rock: return MeshId::Rock;
    case ShapeKind::Cell: break;                                          // drawn by its number
    }
    return MeshId::Box;
}

void App::collect(std::vector<DrawItem>& out, float alpha, const Camera* eye, bool all) const {
    const ObjectId held = grabber_->held();
    const auto look = !show_ && held == kNoObject && !menu_ && !garage_->driven() ? grabber_->look(aim(alpha), tool_ == Tool::Gravity ? Grabber::kGunReach : Grabber::kReach) : std::nullopt;
    const auto press = !show_ && held == kNoObject && !menu_ && !garage_->driven() ? pick(*physics_, aim(alpha), 3.4f) : std::nullopt;
    const bool scan = !show_ && tool_ == Tool::Scanner && held == kNoObject;
    const float night = glm::smoothstep(0.10f, -0.02f, sunDirection().y);
    const Camera cam = eye ? *eye : show_ ? showCam_ : player_->camera(alpha, 1.2f);       // a replay shows the recorded world instead
    const glm::vec3 from = show_ || eye ? cam.pos : player_->eye(alpha);
    const glm::vec3 forward = cam.forward;
    const ImVec2 screen = ImGui::GetIO().DisplaySize;
    const float wide = std::tan(glm::radians(user_.fov) * 0.5f), side = wide * std::max(1.0f, screen.x / std::max(1.0f, screen.y));
    const float corner = 0.96f / std::sqrt(1 + wide * wide + side * side);             // cosine of the angle to the corners of the picture
    constexpr float kFarAway = 100;                                                    // beyond the reach of the shadows
    const auto& objs = show_ ? show_->world().objects : physics_->objects();
    const auto& spots = show_ ? show_->world().spots : physics_->spots();
    drawWater(out);
    for (ObjectId i = 0; i < objs.size(); ++i) {
        // Far things matter only when they are in view and big enough to see. Nearer ones may still throw a shadow into it.
        const Physics::Spot& spot = spots[i];
        if (const glm::vec3 v = spot.pos - cam.pos; !all && glm::dot(v, v) > kFarAway * kFarAway) {
            const float dist = glm::length(v);
            if (spot.across * 700 < dist || glm::dot(v, forward) < dist * corner - spot.reach) continue;
        }
        const Object& o = objs[i];
        if (!o.alive || o.desc.shape == ShapeKind::Land) continue;                  // hills are drawn in pieces, with the painted ground
        float lamps = o.desc.inside == 1 && show_ && !o.debris ? 1.0f : 0.0f;
        if (o.desc.inside && !show_) {                                              // hidden behind the walls of a tower, as long as it is whole
            const int site = o.desc.inside == 1 || glm::distance(o.curr.pos, cam.pos) > 80 ? destruction_->siteOf(i) : -1;
            const auto at = [&](const Destruction::Site& s) { return cam.pos.x > s.lo.x - 6 && cam.pos.x < s.hi.x + 6 && cam.pos.z > s.lo.y - 6 && cam.pos.z < s.hi.y + 6; };       // in it, or at its door
            if (site >= 0) {
                const auto& own = destruction_->sites()[static_cast<size_t>(site)];
                const auto& s = own.host >= 0 ? destruction_->sites()[static_cast<size_t>(own.host)] : own;
                if (!at(s) && s.standing == s.planned) continue;
                if (o.desc.inside == 1 && !o.debris && s.standing * 20 > s.planned * 19) lamps = 1;       // until the building is badly hurt: then the power is out
            }
        }
        const bool cave = land::cave(spot.pos);                                      // the halls of the Military Base have their own lamps, day and night
        const Material& m = material(o.desc.mat);
        DrawItem d;
        d.mesh = meshFor(o.desc.shape);
        if (o.desc.shape == ShapeKind::Cell) d.cell = o.desc.cell;
        d.wear = o.damage > 0 && o.desc.shape != ShapeKind::Cell ? destruction_->wear(o) : 0;
        if (!pitHoles_.empty() && !o.desc.dynamic && !o.desc.structural && digging_->ground().slab(i)) d.wear = -1;
        d.pos = glm::mix(o.prev.pos, o.curr.pos, alpha);
        d.rot = glm::slerp(o.prev.rot, o.curr.rot, alpha);
        d.size = o.desc.size;
        if (o.squash != 0) {                                              // rubber flattens against what it hit
            const glm::vec3 up = glm::abs(glm::inverse(d.rot) * glm::vec3(0, 1, 0));
            const int k = up.x > up.y && up.x > up.z ? 0 : up.y > up.z ? 1 : 2;
            d.size *= 1 + o.squash * 0.5f;
            d.size[k] = o.desc.size[k] * (1 - o.squash);
        }
        if (o.desc.word > 0 && (o.desc.word < 65536 || (!o.debris && (o.desc.shape == ShapeKind::Box || o.desc.shape == ShapeKind::Cylinder)))) d.roughness = static_cast<float>(o.desc.word);   // the shader reads the word from here
        const float smallest = std::min({d.size.x, d.size.y, d.size.z});
        d.bevel = o.desc.shape == ShapeKind::Box ? std::max(0.001f, std::min(m.bevel, smallest * 0.12f)) : 0;
        d.surface = o.desc.surface >= 0 ? o.desc.surface : static_cast<int>(o.desc.mat);
        if (d.surface == static_cast<int>(Surface::Brick) && smallest < 0.2f && std::string_view(o.desc.name) == "Brick" && !o.debris) d.surface = static_cast<int>(Surface::Clay);
        if (d.surface == static_cast<int>(Surface::Wild)) d.bevel = 0;             // open ground has no joints
        d.tint = o.desc.tint * (1 - 0.88f * (show_ ? show_->world().soot[i] : fire_->soot(i)));
        if (d.surface == static_cast<int>(Surface::Paint) && o.desc.shape == ShapeKind::Box) { d.mesh = MeshId::SoftBox; d.bevel = std::min(0.10f, smallest * 0.42f); }
        if (d.surface == static_cast<int>(Surface::Pane) && o.desc.shape == ShapeKind::Box && smallest > 0.3f) { d.mesh = MeshId::SoftBox; d.bevel = 0.12f; }
        if (o.desc.model == static_cast<int>(CarPart::Coach) && o.desc.shape == ShapeKind::Box && !o.debris) {
            // The side reaches down between the wheels, further than the box the physics knows.
            const bool wide = o.desc.word == 3 || o.desc.word == 5;            // a hood and a cab are wider than long
            if ((d.size.z > d.size.x) != wide) { std::swap(d.size.x, d.size.z); d.rot = d.rot * glm::angleAxis(-1.5707963f, glm::vec3(0, 1, 0)); }
            const float down = o.desc.word == 1 ? 0.46f : o.desc.word >= 4 ? 0.44f : o.desc.word == 2 ? 0.34f : 0.36f;
            DrawItem well = d;                                                 // the dark behind the wheels
            well.size.z *= 0.66f;
            well.size.x -= 0.1f;
            well.surface = static_cast<int>(Surface::Trim);
            well.tint = glm::vec3(0.012f);
            well.roughness = 1;
            d.size.y += down;
            d.pos -= d.rot * glm::vec3(0, down * 0.5f, 0);
            well.size.y = d.size.y - 0.1f;
            well.pos = d.pos;
            out.push_back(well);
            d.mesh = MeshId::SoftBox;
            d.bevel = o.desc.word == 1 ? 0.13f : 0.09f;
            d.surface = static_cast<int>(Surface::Coach);
        } else if (o.desc.model >= kAirModel) {
            // Aircraft: the skin of this piece, and what is dark about it. The physics lays round pieces on their side, the skins have the nose at +x.
            const size_t skin = static_cast<size_t>(o.desc.model - kAirModel) * 2;
            if (!o.debris && skin + 1 < airMeshes().size() && (o.desc.shape == ShapeKind::Box || o.desc.shape == ShapeKind::Cylinder)) {
                if (o.desc.shape == ShapeKind::Cylinder) { d.size = {d.size.y, d.size.x, d.size.z}; d.rot = d.rot * glm::angleAxis(-1.5707963f, glm::vec3(0, 0, 1)); }
                d.bevel = 0;
                d.mesh = MeshId::Box;
                if (!airMeshes()[skin + 1].ix.empty()) {
                    DrawItem dark = d;
                    dark.cell = airCell(static_cast<int>(skin) + 1);
                    dark.surface = static_cast<int>(Surface::Trim);
                    dark.tint = glm::vec3(0.045f);
                    out.push_back(dark);
                }
                if (airMeshes()[skin].ix.empty()) continue;
                d.cell = airCell(static_cast<int>(skin));
                if (o.desc.mat == MaterialId::Steel) { d.surface = static_cast<int>(Surface::Paint); d.roughness = !flies(o.desc.model - kAirModel) ? (d.tint.b > d.tint.r * 0.3f ? 21.0f : 22.0f) : d.tint.b < d.tint.r * 0.65f && d.tint.g > d.tint.r * 0.6f ? 23.0f : 20.0f; }     // the word for panel lines, dull or glossy paint, see forward.frag
            }
        } else if (o.desc.model && o.desc.shape == ShapeKind::Box && !o.debris) {
            static constexpr Surface kLooks[] = {Surface::CarBody, Surface::CarGlass, Surface::CarRoof, Surface::CarLamp, Surface::CarTail};
            d.mesh = static_cast<MeshId>(static_cast<int>(MeshId::CarBody) + o.desc.model - 1);
            d.surface = static_cast<int>(kLooks[o.desc.model - 1]);
            d.bevel = 0;
            if ((d.size.z > d.size.x) != (o.desc.model > 3)) { std::swap(d.size.x, d.size.z); d.rot = d.rot * glm::angleAxis(-1.5707963f, glm::vec3(0, 1, 0)); }       // parked facing south
        }
        else if (o.desc.shape == ShapeKind::Cylinder && o.desc.mat == MaterialId::Rubber && !o.debris && std::string_view(o.desc.name) == "Wheel") { d.mesh = MeshId::CarWheel; d.surface = static_cast<int>(Surface::CarWheel); }
        d.metallic = d.surface == static_cast<int>(Surface::Steel) ? 1.0f : 0.0f;
        d.glass = o.desc.mat == MaterialId::Glass && o.desc.surface < 0;    // painted glass is a mirror, not a window
        if (o.desc.mat == MaterialId::Glass && !d.glass) d.roughness = 0.12f;
        // Whole eighths keep board edges lined up; the pattern still differs from object to object.
        d.offset = o.desc.dynamic ? static_cast<float>((i * 7u) % 16u) / 16.0f : 0;
        if (!o.desc.dynamic) d.offset = static_cast<float>((i * 5u) % 4u) * 0.25f;
        if (o.desc.surface == static_cast<int>(Surface::Asphalt) || o.desc.surface == static_cast<int>(Surface::Dirt)) d.offset = 0;
        if (o.desc.dynamic && d.surface == static_cast<int>(Surface::Clay)) d.tint *= 0.82f + 0.045f * static_cast<float>((i * 13u) % 8u);
        if (o.desc.dynamic && d.surface == static_cast<int>(Surface::Wood)) d.tint *= 0.86f + 0.035f * static_cast<float>((i * 11u) % 8u);
        if (o.desc.light > 0 && !o.desc.dynamic) d.glow = o.desc.light * (cave ? 1.0f : night) * 14;
        if (cave && d.glow <= 0) d.glow = -kCaveLamps;
        if (lamps > 0 && d.glow <= 0) d.glow = -kLamps;
        if (look && look->object == i) d.glow = 0.55f;
        if (press && press->object == i && district_->hint(i)) d.glow = 1.2f;
        if (scan && destruction_->isStanding(i)) {                        // green carries little, red is about to give way
            const float u = std::min(destruction_->load(i), 1.0f);
            d.tint = glm::mix(glm::mix(glm::vec3(0.04f, 0.42f, 0.16f), glm::vec3(0.85f, 0.62f, 0.04f), std::min(1.0f, u * 2.2f)), glm::vec3(0.90f, 0.05f, 0.03f), glm::smoothstep(0.45f, 0.95f, u));
            d.surface = static_cast<int>(Surface::PaintedSmooth);
            d.metallic = 0;
            d.glass = false;
            d.glow = 0.5f;
        }
        if (o.desc.shape == ShapeKind::Box && (o.desc.profile || o.desc.bend != glm::vec2(0))) {
            // Steel sections: a web between two flanges, in short straight pieces where the bar is bent.
            const std::vector<BarPiece> straight{{{}, o.desc.size}};
            if (o.desc.bend == glm::vec2(0) && glm::distance(d.pos, from) > 55) { out.push_back(d); continue; }   // too far away to see its shape
            for (const BarPiece& b : o.desc.bend == glm::vec2(0) ? straight : barPieces(o.desc.size, o.desc.bend)) {
                DrawItem p = d;
                p.pos = d.pos + d.rot * b.at.pos;
                p.rot = d.rot * b.at.rot;
                p.size = b.size;
                if (!o.desc.profile) { out.push_back(p); continue; }
                const int L = b.size.x >= b.size.y && b.size.x >= b.size.z ? 0 : b.size.y >= b.size.z ? 1 : 2, u = (L + 1) % 3, w = (L + 2) % 3;
                const int deep = b.size[u] > b.size[w] ? u : w, wide = deep == u ? w : u;
                const float t = 0.022f;
                p.bevel = 0.003f;
                DrawItem web = p;
                web.size[wide] = 0.014f;
                web.size[deep] -= 2 * t;
                out.push_back(web);
                for (float side : {-1.0f, 1.0f}) {
                    DrawItem flange = p;
                    glm::vec3 at(0);
                    at[deep] = side * (b.size[deep] - t) * 0.5f;
                    flange.pos = p.pos + p.rot * at;
                    flange.size[deep] = t;
                    out.push_back(flange);
                }
            }
            continue;
        }
        if (std::string_view(o.desc.name) != "Crate" || d.glass) { out.push_back(d); continue; }
        // A crate is drawn as boards inside a frame of twelve battens.
        const float b = 0.085f * d.size.x, half = d.size.x * 0.5f - b * 0.5f;
        DrawItem core = d;
        core.size = d.size - glm::vec3(b * 0.55f);
        out.push_back(core);
        const glm::quat along[3] = {glm::angleAxis(1.5707963f, glm::vec3(0, 1, 0)), glm::angleAxis(1.5707963f, glm::vec3(1, 0, 0)), glm::quat(1, 0, 0, 0)};
        for (int axis = 0; axis < 3; ++axis)
            for (int k = 0; k < 4; ++k) {
                glm::vec3 at(0);
                at[(axis + 1) % 3] = k & 1 ? half : -half;
                at[(axis + 2) % 3] = k & 2 ? half : -half;
                DrawItem batten = d;
                batten.pos = d.pos + d.rot * at;
                batten.rot = d.rot * along[axis];
                batten.size = {b, b, d.size.x - (axis == 1 ? 0.0f : 2 * b * (axis == 0 ? 0.0f : 1.0f)) - 0.002f * static_cast<float>(axis)};
                batten.offset = static_cast<float>((i * 3u + static_cast<uint32_t>(axis * 4 + k)) % 16u) / 16.0f;
                batten.tint = d.tint * 1.12f;
                out.push_back(batten);
            }
    }
    for (const Physics::Rope& r : show_ ? show_->tick().ropes : physics_->ropes()) {
        if (r.object >= objs.size() || !objs[r.object].alive) continue;
        const Object& o = objs[r.object];
        const glm::vec3 end = glm::mix(o.prev.pos, o.curr.pos, alpha) + glm::slerp(o.prev.rot, o.curr.rot, alpha) * glm::vec3(0, o.desc.size.y * 0.5f, 0);
        const glm::vec3 d = r.anchor - end;
        DrawItem c;
        c.mesh = MeshId::Cylinder;
        c.pos = (r.anchor + end) * 0.5f;
        c.rot = glm::rotation(glm::vec3(0, 1, 0), glm::normalize(d));
        c.size = {0.045f, glm::length(d), 0.045f};
        c.surface = static_cast<int>(Surface::Steel);
        c.metallic = 1;
        c.tint = glm::vec3(0.4f);
        out.push_back(c);
    }
    district_->moving(out);
    for (DrawItem d : district_->paint()) { d.glow *= night * 14; if (!d.glass) d.wear = -1; out.push_back(d); }
    if (!surge_) out.push_back(district_->bay());
    drawPits(out);
    if (show_) {
        const Recorder::Tick& t = show_->tick();
        drawVehicles(out, *t.vehicles, objs, cam.pos, alpha);
        Walker w = t.walker;
        w.feet = glm::mix(show_->tickBefore().walker.feet, w.feet, alpha);
        if (!w.riding && showView_ != ShowView::Eyes) drawAvatar(out, w);
        return;
    }
    if (ghost_) {
        DrawItem d;
        d.pos = ghost_->desc.at.pos;
        d.size = ghost_->desc.size + glm::vec3(0.01f);
        d.surface = static_cast<int>(Surface::PaintedSmooth);
        d.tint = ghost_->problem ? glm::vec3(1.0f, 0.10f, 0.04f) : glm::vec3(0.15f, 0.85f, 0.35f);
        d.glass = true;
        d.glow = 3;
        out.push_back(d);
    }
    drawArsenal(out);
    drawVehicles(out, garage_->vehicles(), objs, player_->eye(1), alpha);
    if (!eye && player_->bodyVisible() && !garage_->driven()) { Walker w = walker(); w.feet = player_->feet(alpha); const glm::vec3 grip = toolHand().first; drawAvatar(out, w, tool_ == Tool::Hands || w.carry ? nullptr : &grip); }
}

// The tool in view, and the charges already placed.
std::pair<glm::vec3, glm::quat> App::toolHand() const {
    const glm::quat turn = glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0)) * glm::angleAxis(player_->pitch() * 0.7f, glm::vec3(1, 0, 0));
    return {player_->feet(alpha_) + glm::vec3(0, 1.08f - 0.45f * walker().crouch, 0) + turn * glm::vec3(0.24f, 0, -0.34f), turn};
}

void App::drawTool(std::vector<DrawItem>& out, const Camera& cam) const {
    auto box = [&](glm::vec3 pos, glm::quat rot, glm::vec3 size, float round, glm::vec3 tint, Surface s, float metallic = 0) {
        DrawItem d;
        d.mesh = MeshId::SoftBox;
        d.pos = pos;
        d.rot = rot;
        d.size = size;
        d.bevel = round;
        d.surface = static_cast<int>(s);
        d.tint = tint;
        d.metallic = metallic;
        out.push_back(d);
    };
    auto charge = [&](glm::vec3 pos, glm::quat rot, float kg) {
        const float s = 0.13f * std::cbrt(kg / 2);
        box(pos, rot, glm::vec3(s * 1.5f, s, s * 0.6f), 0.01f, {0.75f, 0.62f, 0.40f}, Surface::Plastic);
        box(pos + rot * glm::vec3(0, 0, s * 0.32f), rot, {s * 0.6f, s * 0.5f, 0.02f}, 0.004f, {0.05f, 0.05f, 0.06f}, Surface::Plastic);
        box(pos + rot * glm::vec3(s * 0.12f, 0, s * 0.42f), rot, glm::vec3(0.012f), 0.005f, {1, 0.05f, 0.03f}, Surface::Plastic);
        out.back().glow = std::fmod(clock_, 1.0f) < 0.5f ? 25.0f : 2.0f;
    };
    for (const Breaker::Charge& c : breaker_->charges()) {
        const Object* o = physics_->get(c.on);
        if (!o) continue;
        const glm::quat q = glm::slerp(o->prev.rot, o->curr.rot, alpha_);
        const glm::vec3 n = q * c.normal;
        charge(glm::mix(o->prev.pos, o->curr.pos, alpha_) + q * c.at + n * 0.03f, glm::rotation(glm::vec3(0, 0, 1), n), c.kg);
    }
    if (tool_ == Tool::Hands || grabber_->held() != kNoObject) return;
    glm::vec3 hand = cam.pos + cam.rot * glm::vec3(0.46f, -0.46f, -0.80f);
    glm::quat turn = cam.rot;
    if (player_->bodyVisible()) {                                         // third person: beside the right hand
        std::tie(hand, turn) = toolHand();
    }
    if (handTool(out, hand, turn)) return;
    if (tool_ == Tool::Hammer) {
        const float t = 1 - breaker_->swing();                            // up and back, then down hard
        const float a = breaker_->swing() <= 0 ? 0.25f : t < 0.35f ? glm::mix(0.25f, 1.15f, t / 0.35f) : t < 0.5f ? glm::mix(1.15f, -0.85f, (t - 0.35f) / 0.15f) : glm::mix(-0.85f, 0.25f, (t - 0.5f) / 0.5f);
        const glm::quat q = turn * glm::angleAxis(0.30f, glm::vec3(0, 0, 1)) * glm::angleAxis(a - 0.35f, glm::vec3(1, 0, 0));
        box(hand + q * glm::vec3(0, 0.16f, 0), q, {0.032f, 0.66f, 0.038f}, 0.012f, {0.9f, 0.75f, 0.55f}, Surface::Wood);
        box(hand + q * glm::vec3(0, 0.49f, 0), q, {0.075f, 0.080f, 0.20f}, 0.014f, glm::vec3(0.45f), Surface::Steel, 1);
    } else if (tool_ == Tool::Gravity || tool_ == Tool::Repair) {
        const bool fix = tool_ == Tool::Repair;
        const glm::vec3 light = fix ? glm::vec3(0.15f, 1.0f, 0.45f) : glm::vec3(0.15f, 0.55f, 1.0f);
        box(hand, turn, {0.085f, 0.11f, 0.34f}, 0.025f, fix ? glm::vec3(0.80f, 0.80f, 0.76f) : glm::vec3(0.10f, 0.12f, 0.16f), Surface::Plastic);
        box(hand + turn * glm::vec3(0, -0.10f, 0.06f), turn * glm::angleAxis(0.3f, glm::vec3(1, 0, 0)), {0.045f, 0.14f, 0.055f}, 0.018f, glm::vec3(0.05f), Surface::Plastic);
        for (float a : {0.0f, 2.094f, 4.189f}) box(hand + turn * glm::vec3(std::sin(a) * 0.05f, std::cos(a) * 0.05f, -0.22f), turn, {0.018f, 0.018f, 0.14f}, 0.008f, glm::vec3(0.5f), Surface::Steel, 1);
        box(hand + turn * glm::vec3(0, 0, -0.19f), turn, glm::vec3(0.055f), 0.027f, light, Surface::Plastic);
        out.back().glow = 12;
        if (const auto to = mender_->beam(); fix && to) {
            const glm::vec3 a = hand + turn * glm::vec3(0, 0, -0.30f), d = *to - a;
            box((a + *to) * 0.5f, glm::rotation(glm::vec3(0, 0, 1), glm::normalize(d)), {0.012f, 0.012f, glm::length(d)}, 0.005f, light, Surface::Plastic);
            out.back().glow = 30;
        }
    } else if (tool_ == Tool::Scanner) {
        const glm::quat q = turn * glm::angleAxis(-0.35f, glm::vec3(1, 0, 0));
        box(hand + turn * glm::vec3(-0.06f, 0.06f, 0), q, {0.24f, 0.17f, 0.03f}, 0.012f, {0.08f, 0.09f, 0.10f}, Surface::Plastic);
        box(hand + turn * glm::vec3(-0.06f, 0.06f, 0) + q * glm::vec3(0, 0, 0.012f), q, {0.21f, 0.14f, 0.012f}, 0.004f, {0.10f, 0.55f, 0.30f}, Surface::Plastic);
        out.back().glow = 2.5f;
    } else if (tool_ == Tool::Build) {
        box(hand + turn * glm::vec3(-0.05f, 0.05f, 0), turn * glm::angleAxis(-0.5f, glm::vec3(1, 0, 0)), {0.26f, 0.19f, 0.012f}, 0.004f, {0.05f, 0.20f, 0.42f}, Surface::PaintedSmooth);
        box(hand + turn * glm::vec3(0.02f, 0.09f, -0.03f), turn * glm::angleAxis(0.7f, glm::vec3(0, 0, 1)), {0.012f, 0.15f, 0.012f}, 0.005f, {0.95f, 0.62f, 0.05f}, Surface::Plastic);
    } else if (tool_ == Tool::Charges) charge(hand + turn * glm::vec3(-0.03f, 0.06f, 0), turn * glm::angleAxis(0.5f, glm::vec3(0, 1, 0)), breaker_->chargeSize);
    else {
        box(hand, turn, {0.075f, 0.10f, 0.26f}, 0.02f, {0.85f, 0.42f, 0.04f}, Surface::Plastic);
        box(hand + turn * glm::vec3(0, -0.09f, 0.05f), turn * glm::angleAxis(0.3f, glm::vec3(1, 0, 0)), {0.045f, 0.13f, 0.055f}, 0.018f, glm::vec3(0.06f), Surface::Plastic);
        box(hand + turn * glm::vec3(0, 0.02f, -0.19f), turn, {0.022f, 0.022f, 0.14f}, 0.009f, glm::vec3(0.6f), Surface::Steel, 1);
        if (auto s = breaker_->spark()) {
            box(*s, turn, glm::vec3(0.035f), 0.017f, {1, 0.75f, 0.4f}, Surface::Plastic);
            out.back().glow = 60;
        }
    }
}

static std::string quoted(const std::string& s) { std::string o; for (char c : s) { if (c == '"' || c == '\\') o += '\\'; if (static_cast<unsigned char>(c) >= 32) o += c; } return o; }      // a name can be anything
std::string App::state() const {
    const glm::vec3 f = player_->feet(1);
    std::ostringstream o;
    const auto hit = pick(*physics_, aim(1), 8);
    o << "{\"aim\":\"" << (hit ? physics_->objects()[hit->object].desc.name : "") << "\",\"far\":" << (hit ? glm::distance(hit->point, player_->eye(1)) : 0.0f) << ",\"x\":" << f.x << ",\"y\":" << f.y << ",\"z\":" << f.z << ",\"yaw\":" << player_->yaw() << ",\"pitch\":" << player_->pitch()
      << ",\"third\":" << static_cast<int>(player_->view()) << ",\"clock\":" << clock_ << ",\"home\":" << !started_ << ",\"crouch\":" << player_->crouching() << ",\"menu\":" << menu_ << ",\"picker\":" << quick_ << ",\"page\":" << static_cast<int>(page_) << ",\"slow\":" << slow_
      << ",\"held\":" << grabber_->held() << ",\"spawned\":" << physics_->spawnedCount() << ",\"moving\":" << physics_->movingCount()
      << ",\"item\":" << item_ << ",\"material\":" << mat_ << ",\"fps\":" << fps_ << ",\"share\":" << autoShare_ << ",\"scale\":" << user_.gfx.renderScale
      << ",\"msaa\":" << user_.gfx.msaa << ",\"physMs\":" << physMs_ << ",\"standing\":" << destruction_->standing() << ",\"load\":" << destruction_->worstLoad() << ",\"tool\":" << static_cast<int>(tool_) << ",\"charges\":" << breaker_->charges().size() << ",\"stats\":" << user_.showStats << ",\"near\":\"" << (near_ >= 0 ? destruction_->sites()[static_cast<size_t>(near_)].name : "") << "\",\"whole\":" << (near_ >= 0 ? whole_[static_cast<size_t>(near_)] : 0)
      << ",\"planned\":" << (near_ >= 0 ? destruction_->sites()[static_cast<size_t>(near_)].planned : 0) << ",\"message\":\"" << message_ << "\",\"byGun\":" << (grabber_->held() != kNoObject && grabber_->byGun()) 
      << ",\"surge\":" << slides_->surgeAge() << ",\"wave\":" << surge_ << ",\"erupt\":" << slides_->eruptAge() << ",\"lavaHere\":" << slides_->rockAt({f.x, f.z}) << ",\"hot\":" << slides_->hot(f) << ",\"deepHere\":" << slides_->bay.depth({f.x, f.z}) << ",\"craters\":" << pitHoles_.size() << ",\"dug\":" << digging_->pits().height({f.x, f.z}) << ",\"burning\":" << fire_->burning() << ",\"cables\":" << arsenal_->cables().size() << ",\"replay\":" << (show_ ? show_->at() : -1.0f) << ",\"replayEnd\":" << (show_ ? show_->end() : 0.0f) << ",\"replayBest\":" << (show_ && showing_ == kBest) << ",\"showing\":" << showing_ << ",\"tapes\":" << recorder_.tapes().size() << ",\"taping\":" << recorder_.taping() << ",\"tapeSeconds\":" << recorder_.tapeSeconds() << ",\"tapeFull\":" << recorder_.tapeFull() << ",\"replayView\":" << static_cast<int>(showView_) << ",\"replaySpeed\":" << showSpeed_ << ",\"paused\":" << paused_ << ",\"replayCam\":[" << showCam_.pos.x << "," << showCam_.pos.y << "," << showCam_.pos.z << "],\"bestLost\":" << (recorder_.best() ? recorder_.best()->lost : 0) << ",\"gone\":" << [&] { int n = 0; for (int g : destruction_->missing()) n += g; return n; }() << ",\"disaster\":\"" << (disasters_->tornado() ? "Tornado" : disasters_->quake() ? "Earthquake" : !disasters_->meteors().empty() ? "Meteor" : "") << "\"" << mapState() << ",\"flood\":" << slides_->flooding() << ",\"lakeTop\":" << slides_->lake.top({land::kRiver, -230}) << ",\"wetTown\":" << slides_->lake.depth({-150, 32}) << ",\"boosters\":" << arsenal_->boosters().size() << ",\"busy\":" << arsenal_->busy() << ",\"reeling\":" << arsenal_->reeling()
      << ",\"challenge\":\"" << (work_.challenge() ? work_.challenge()->id : "") << "\",\"challengeState\":" << static_cast<int>(work_.state()) << ",\"done\":" << work_.done() << ",\"used\":" << work_.used() << ",\"challengeTime\":" << work_.time()
      << ",\"stars\":" << career_.stars() << ",\"board\":" << static_cast<int>(board_) << ",\"tab\":" << static_cast<int>(boardTab_) << ",\"chosen\":\"" << chosen_ << "\",\"felled\":" << career_.felled.size()
      << ",\"awards\":" << std::count_if(awards().begin(), awards().end(), [&](auto& a) { return career_.has(a.id); }) << ",\"hammer\":" << breaker_->hammerForce << ",\"kept\":" << kept_ << ",\"height\":" << (garage_->driven() ? garage_->height(*garage_->driven()) : 0.0f) << ",\"flying\":" << (garage_->driven() && garage_->driven()->cruise > 0) << ",\"nukes\":" << disasters_->nukes().size() << ",\"clouds\":" << disasters_->clouds().size() << ",\"cloudAge\":" << (disasters_->clouds().empty() ? 0.0f : disasters_->clouds().back().age) << ",\"armed\":" << disasters_->armed() << ",\"driving\":\"" << (garage_->driven() ? garage_->driven()->model->name : "") << "\",\"speed\":" << (garage_->driven() ? garage_->speed(*garage_->driven()) : 0) << ",\"super\":" << (garage_->driven() && garage_->driven()->super) << ",\"boomed\":" << destruction_->boomed() << ",\"condition\":" << (garage_->driven() ? garage_->health(*garage_->driven()) : 0) << ",\"weather\":\"" << Weather::kNames[static_cast<int>(weather_->kind())] << "\",\"rain\":" << weather_->now().rain << ",\"snow\":" << weather_->now().snow << ",\"fog\":" << weather_->now().fog << ",\"wet\":" << weather_->now().wet << ",\"weatherChanges\":" << weather_->changes << ",\"region\":\"" << region_ << "\",\"swimming\":" << player_->swimming() << ",\"gears\":" << career_.found.size() << ",\"vehicles\":" << garage_->vehicles().size() << ",\"pick\":" << static_cast<int>(pick_) << ",\"saved\":[";
    for (const Saved& v : saved_) o << (&v == saved_.data() ? "" : ",") << "{\"name\":\"" << quoted(v.name) << "\",\"seconds\":" << v.seconds << ",\"bytes\":" << v.bytes << "}";
    o << "],\"ui\":{";
    const char* comma = "";
    for (const auto& [name, at] : spots()) { o << std::exchange(comma, ",") << "\"" << quoted(name) << "\":[" << static_cast<int>(at.x) << "," << static_cast<int>(at.y) << "]"; }     // where every button is
    o << "}}";
    return o.str();
}

// Sets up a fixed view for test pictures and stops time there.
void App::scene(const std::string& full) {
    if (show_) closeReplay();
    const std::string name = full.find_first_of("@!") == std::string::npos ? full : full.substr(full.find_first_of("@!") + 1);
    frozen_ = false;
    started_ = true;
    autoShare_ = 1;
    menu_ = quick_ = map_ = atHome_ = fromHome_ = false;
    messageTime_ = 0;
    hour_ = 9.4f;
    if (float h; std::sscanf(full.c_str(), "at %f@", &h) == 1) hour_ = h;        // "at 22.5@City gate" is that place at half past ten in the evening
    tool_ = Tool::Hammer;
    auto skip = [&](int n, const MoveInput& m = {}) {
        for (int i = 0; i < n; ++i) { player_->step(m); grabber_->step(aim(1), player_->yaw()); district_->step(); physics_->step(); destruction_->step(); for (const Puff& p : destruction_->takePuffs()) effects_.add(p); effects_.step(Physics::kStep, 9.81f); player_->update(Physics::kStep); }
    };
    auto stand = [&](glm::vec3 p, float yaw, float pitch) { player_->teleport(p, yaw, pitch); skip(8); };
    player_->setView(Player::View::First);
    leaveChallenge();
    board_ = Board::None;
    toasts_.clear();
    reset();
    messageTime_ = 0;
    player_->teleport({-2.5f, 0.1f, 8.5f}, 2.06f, -0.06f);                // the views below are in the test yard
    // "Storm@City gate" is that place in that weather, "Storm!City gate" with lightning in view.
    weather_->clear();
    weather_->changes = false;
    if (const size_t cut = full.find_first_of("@!"); cut != std::string::npos)
        for (int k = 0; k < static_cast<int>(WeatherKind::Count); ++k) if (full.substr(0, cut) == Weather::kNames[k]) weather_->set(static_cast<WeatherKind>(k), true);
    for (const auto& p : district_->places()) if (name == p.name || name == std::string("scan ") + p.name) { stand(p.at, p.yaw, p.pitch + 0.04f); if (name != p.name) tool_ = Tool::Scanner; }
    if (name == "bare") { bare_ = !bare_; return; }
    if (float x, y, z, yaw, pitch; std::sscanf(name.c_str(), "spot %f %f %f %f %f", &x, &y, &z, &yaw, &pitch) == 5) stand({x, y, z}, yaw, pitch);
    // "pit x z kilograms away yaw" is what that much leaves behind there, seen from so far away.
    if (float x, z, kg, far, yaw; std::sscanf(name.c_str(), "pit %f %f %f %f %f", &x, &z, &kg, &far, &yaw) == 5) {
        const float y = std::max(digging_->ground().height({x, z}), -5.0f);
        destruction_->explode({x, y + 0.3f, z}, kg);
        for (const auto& b : destruction_->takeBlasts()) digging_->blast(b.at, b.kg);
        const glm::vec2 from = glm::vec2(x, z) + far * glm::vec2(std::sin(yaw), std::cos(yaw));
        stand({from.x, digging_->pits().height(from) + 0.1f, from.y}, yaw, -std::atan2(1.7f, far));
        skip(240);
    }
    // "nuke x z seconds" is what stands over that spot so long after a nuclear bomb went off there, seen from the valley.
    if (float x, z, after; std::sscanf(name.c_str(), "nuke %f %f %f", &x, &z, &after) == 3) {
        stand({100, 0.1f, -214}, std::atan2(100 - x, -214 - z), 0.17f);
        disasters_->burst({x, 1, z});
        for (int i = 0; i < static_cast<int>(after * 60); ++i) { disasters_->step(); physics_->step(); destruction_->step(); }
    }
    // "flood 9 -150 0.2 40 0.3 -0.1": nine seconds after the dam broke, from that spot.
    // "wave 20 ...": the same with a tsunami, and "lava 30 ..." with the volcano.
    for (const char* what : {"flood %f %f %f %f %f %f", "wave %f %f %f %f %f %f", "lava %f %f %f %f %f %f"}) if (float after, x, y, z, yaw, pitch; std::sscanf(name.c_str(), what, &after, &x, &y, &z, &yaw, &pitch) == 6) {
        if (*what == 'f') slides_->flood(); else if (*what == 'w') slides_->surge(); else slides_->erupt();
        for (int i = 0; i < static_cast<int>(after * 60); ++i) {
            slides_->step(); water_->step(); district_->step(); disasters_->step(); physics_->step(); destruction_->step(); fire_->step();
            showSlides(Physics::kStep);
            for (const Puff& p : destruction_->takePuffs()) effects_.add(p);
            effects_.step(Physics::kStep, 9.81f);
        }
        player_->teleport({x, y, z}, yaw, pitch);
        shake_ = 0;
    }
    if (name == "third") { player_->setView(Player::View::Behind); MoveInput m; m.move = {0.3f, 1}; skip(40, m); }
    if (name == "materials") stand({0, 0.05f, -0.8f}, 0, -0.18f);
    if (name == "steel") stand({-6, 0.05f, -1.5f}, 0.62f, -0.02f);
    if (name == "bricks") stand({-9.2f, 0.05f, 5.4f}, 0.55f, -0.25f);
    if (name == "hold") {
        player_->setView(Player::View::Behind);
        stand({9.45f, 0.05f, 5.6f}, 0, -0.10f);                           // the camera looks over the right shoulder
        const glm::vec3 to = glm::vec3(10, 3.55f, 3) - player_->eye(1);
        player_->look(0, std::atan2(to.y, -to.z) - player_->pitch());
        grabber_->grab(aim(1), player_->yaw());
        player_->look(0.5f, -0.35f);
        skip(50);
    }
    if (name == "impact") {
        stand({10, 0.05f, 9.5f}, 0, 0.10f);
        const ObjectId ball = spawnAt(*physics_, 8, MaterialId::Steel, 1.0f, player_->eye(1), {0, 0, -1}, 0);
        physics_->bodies().SetLinearVelocity(physics_->get(ball)->body, {0, 1.5f, -17});
        skip(26);
    }
    if (name == "round" || name == "round broken") {                      // round things, whole and just broken
        stand({9.5f, 0.05f, 9.5f}, 0, -0.30f);
        const std::pair<int, MaterialId> things[] = {{6, MaterialId::Concrete}, {7, MaterialId::Steel}, {8, MaterialId::Stone}, {8, MaterialId::Wood}, {9, MaterialId::Stone}};
        std::vector<ObjectId> ids;
        for (int i = 0; i < 5; ++i) {
            ObjectDesc d = describe(things[i].first, things[i].second, 1);
            d.at.pos = {7.5f + float(i), d.size.y * 0.5f + 0.02f, 6.3f};
            ids.push_back(physics_->add(d, true));
        }
        skip(30);
        if (name != "round") for (ObjectId id : ids) { const glm::vec3 at = physics_->get(id)->curr.pos; destruction_->hit(id, at, {0, -1, 0}, 60000, 0.8f); }
        skip(14);
    }
    if (name == "building" || name == "hammer" || name == "charges") stand({-2.5f, 0.05f, 7.0f}, 2.18f, 0.10f);
    if (name == "hammer") {                                               // a wall and a corner column under the hammer
        stand({-7.7f, 0.05f, 12.2f}, 1.5707963f, -0.42f);
        for (int i = 0; i < 3; ++i) { if (i == 2) player_->look(0, 0.45f); if (auto h = pick(*physics_, aim(1), 6)) destruction_->hit(h->object, h->point, aim(1).dir, 3800, 3.5f); skip(i ? 14 : 20); }
    }
    if (name == "cracks") {
        stand({-7.6f, 0.05f, 11.2f}, 1.5707963f, 0);
        destruction_->hit(district_->office.columns[0][2][0], {-9.8f, 1.5f, 11}, {-1, 0, 0}, 5200, 1);
        for (ObjectId i : district_->office.bricks) physics_->get(i)->damage = 400;
        skip(60);
    }
    if (name.starts_with("charges")) {
        stand({-1, 0.05f, 5.0f}, 2.22f, 0.12f);
        destruction_->explode({-10.3f, 1.0f, 15}, 3);
        destruction_->explode({-10.3f, 1.0f, 11.3f}, 3);
        skip(name == "charges" ? 14 : name == "charges2" ? 55 : 420);
    }
    if (name.starts_with("tower down")) {                                   // the tallest tower loses its feet
        for (const auto& t : destruction_->sites()) {
            if (t.name != "Meridian tower") continue;
            const glm::vec3 foot{t.centre.x, 1.5f, t.centre.z};
            stand({t.centre.x + 76, 0.2f, t.centre.z + 20}, 1.50f, 0.42f);
            for (glm::vec2 k : {glm::vec2(-7, -7), glm::vec2(0, -7), glm::vec2(-7, 0)}) destruction_->explode(foot + glm::vec3(k.x, 0, k.y), 12);
            if (name != "tower down") skip(60 * std::atoi(name.c_str() + 10));   // "tower down 12": twelve seconds later
            break;
        }
    }
    // "fall 90 6 40 0.5 Parking garage": a second and a half after two charges of 6 kg at its foot, from 40 m away.
    if (int after, at = 0; std::sscanf(name.c_str(), "fall %d %*f %*f %*f %n", &after, &at) == 1 && at > 0) {
        float kg = 0, far = 0, yaw = 0;
        std::sscanf(name.c_str(), "fall %*d %f %f %f", &kg, &far, &yaw);
        for (const auto& t : destruction_->sites()) {
            if (t.name != name.substr(static_cast<size_t>(at))) continue;
            const glm::vec3 foot{t.centre.x, 1.0f, t.centre.z}, from = foot + far * glm::vec3(std::sin(yaw), 0, std::cos(yaw));
            stand({from.x, 0.2f, from.z}, yaw, std::atan2(t.centre.y * 0.8f, far));
            for (glm::vec2 k : {glm::vec2(-7, -7), glm::vec2(-2, -7)}) destruction_->explode(foot + glm::vec3(k.x, 0, k.y), kg);
            skip(after);
            break;
        }
    }
    if (name == "lean") {                                                 // the front columns are gone
        stand({1, 0.05f, 6.0f}, 2.12f, 0.12f);
        for (int k = 0; k < 3; ++k) destruction_->remove(district_->office.columns[0][2][k]);
        skip(48);
    }
    if (name == "evening") { hour_ = 18.1f; stand({-3, 0.05f, 16}, -0.35f, -0.03f); }
    if (full.find('!') != std::string::npos) { const Camera c = player_->camera(1, 1.2f); weather_->strike(c.pos + c.forward * 130.0f, 45); destruction_->step(); }
    frozen_ = name != "play";
    hush();
}
} // namespace fr
