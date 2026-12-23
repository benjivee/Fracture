#include "game/app.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <glm/gtx/quaternion.hpp>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_vulkan.h>

namespace fr {

App::App(const Options& o) : opt_(o) {
    if (!SDL_Init(SDL_INIT_VIDEO)) throw std::runtime_error(SDL_GetError());
    if (char* p = SDL_GetPrefPath("FRACTURE", "FRACTURE")) { prefDir_ = p; SDL_free(p); }
    if (opt_.captureDir.empty()) load();
    window_ = SDL_CreateWindow("FRACTURE", o.width, o.height, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!window_) throw std::runtime_error("FRACTURE needs a graphics card and driver with Vulkan 1.3. Please update your graphics driver, then try again.\n\nDetails: " + std::string(SDL_GetError()));
    SDL_SetWindowMinimumSize(window_, 960, 540);

    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    styleUi();
    ImGui_ImplSDL3_InitForVulkan(window_);
    renderer_ = std::make_unique<Renderer>(window_, user_.gfx, o.validate);
    user_.gfx.msaa = std::min(user_.gfx.msaa, renderer_->maxMsaa());

    physics_ = std::make_unique<Physics>();
    player_ = std::make_unique<Player>(*physics_);
    grabber_ = std::make_unique<Grabber>(*physics_);
    reset();
    message_.clear();
    messageTime_ = 0;
    if (user_.fullscreen) setFullscreen(true);
    setMenu(false);
}

App::~App() {
    if (opt_.captureDir.empty()) save();
    grabber_.reset();
    player_.reset();
    physics_.reset();
    renderer_.reset();
    ImGui_ImplSDL3_Shutdown();
    ImGui::DestroyContext();
    SDL_DestroyWindow(window_);
}

void App::load() {
    std::ifstream f(prefDir_ + "settings.txt");
    std::string key;
    float v = 0;
    while (f >> key >> v) {
        GraphicsSettings& g = user_.gfx;
        if (key == "msaa") g.msaa = v >= 8 ? 8 : v >= 4 ? 4 : v >= 2 ? 2 : 1;
        else if (key == "shadow_size") g.shadowSize = v >= 4096 ? 4096 : v >= 2048 ? 2048 : 1024;
        else if (key == "ambient_occlusion") g.ambientOcclusion = v > 0;
        else if (key == "bloom") g.bloom = std::clamp(v, 0.0f, 0.4f);
        else if (key == "render_scale") g.renderScale = std::clamp(v, 0.5f, 1.5f);
        else if (key == "vsync") g.vsync = v > 0;
        else if (key == "brightness") g.brightness = std::clamp(v, 0.4f, 2.0f);
        else if (key == "fov") user_.fov = std::clamp(v, 55.0f, 110.0f);
        else if (key == "sensitivity") user_.sensitivity = std::clamp(v, 0.1f, 4.0f);
        else if (key == "show_stats") user_.showStats = v > 0;
        else if (key == "invert_y") user_.invertY = v > 0;
        else if (key == "fullscreen") user_.fullscreen = v > 0;
    }
}
void App::save() const {
    std::ofstream f(prefDir_ + "settings.txt");
    const GraphicsSettings& g = user_.gfx;
    f << "msaa " << g.msaa << "\nshadow_size " << g.shadowSize << "\nambient_occlusion " << g.ambientOcclusion << "\nbloom " << g.bloom
      << "\nrender_scale " << g.renderScale << "\nvsync " << g.vsync << "\nbrightness " << g.brightness << "\nfov " << user_.fov
      << "\nsensitivity " << user_.sensitivity << "\nshow_stats " << user_.showStats << "\ninvert_y " << user_.invertY
      << "\nfullscreen " << user_.fullscreen << "\n";
}

void App::setMenu(bool open) {
    menu_ = open;
    SDL_SetWindowRelativeMouseMode(window_, !open && focused_);
    if (open) {
        int w = 0, h = 0;
        SDL_GetWindowSize(window_, &w, &h);
        SDL_WarpMouseInWindow(window_, static_cast<float>(w) * 0.25f, static_cast<float>(h) * 0.5f);
    }
}
void App::setFullscreen(bool on) {
    user_.fullscreen = on;
    SDL_SetWindowFullscreen(window_, on);
}
void App::say(std::string text) { message_ = std::move(text); messageTime_ = 2.6f; }

void App::reset() {
    grabber_->forget();
    const YardInfo y = buildYard(*physics_);
    player_->teleport(y.start, y.startYaw, -0.06f);
    say("Yard reset");
}

glm::vec3 App::sunDirection() const {
    const float a = (hour_ - 12.0f) / 24.0f * 6.2831853f;                 // 0 at noon
    const glm::vec3 d(std::sin(-a), std::cos(a), 0);                      // rises in the +x east
    const float lean = 0.62f;                                             // about 45 degrees north
    return glm::normalize(glm::vec3(d.x, d.y * std::cos(lean) + 0.06f, d.y * std::sin(lean) + 0.18f));
}

Grabber::Aim App::aim(float alpha) const {
    const Camera c = player_->camera(alpha, 1.2f);
    return {c.pos, c.forward, player_->eye(alpha)};
}

Input App::readInput() {
    Input in;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        ImGui_ImplSDL3_ProcessEvent(&e);
        switch (e.type) {
        case SDL_EVENT_QUIT: running_ = false; break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: renderer_->resized(); break;
        case SDL_EVENT_WINDOW_FOCUS_LOST: focused_ = false; setMenu(menu_); break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED: focused_ = true; setMenu(menu_); break;
        case SDL_EVENT_MOUSE_MOTION:
            if (!menu_ && focused_) in.look += glm::vec2(-e.motion.xrel, (user_.invertY ? 1.0f : -1.0f) * e.motion.yrel) * 0.0021f * user_.sensitivity;
            break;
        case SDL_EVENT_MOUSE_WHEEL: if (!menu_) in.wheel += e.wheel.y; break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
            if (menu_) break;
            if (e.button.button == SDL_BUTTON_LEFT) in.throwIt = true;
            if (e.button.button == SDL_BUTTON_RIGHT) in.grab = true;
            break;
        case SDL_EVENT_KEY_DOWN: {
            if (e.key.repeat) break;
            const SDL_Scancode k = e.key.scancode;
            if (k == SDL_SCANCODE_ESCAPE) in.back = true;
            if (k == SDL_SCANCODE_TAB) in.menu = true;
            if (k == SDL_SCANCODE_F3) in.stats = true;
            if (k == SDL_SCANCODE_F5) in.reset = true;
            if (k == SDL_SCANCODE_F11) in.fullscreen = true;
            if (k == SDL_SCANCODE_F12) in.shot = true;
            if (menu_) break;
            if (k == SDL_SCANCODE_E) in.grab = true;
            if (k == SDL_SCANCODE_V) in.view = true;
            if (k == SDL_SCANCODE_Q) in.spawn = true;
            if (k == SDL_SCANCODE_X) in.remove = true;
            if (k == SDL_SCANCODE_T) in.slow = true;
            if (k >= SDL_SCANCODE_1 && k <= SDL_SCANCODE_8) in.materialKey = k - SDL_SCANCODE_1;
            break;
        }
        default: break;
        }
    }
    if (!menu_ && focused_) {
        const bool* k = SDL_GetKeyboardState(nullptr);
        in.move.move = {static_cast<float>(k[SDL_SCANCODE_D] - k[SDL_SCANCODE_A]), static_cast<float>(k[SDL_SCANCODE_W] - k[SDL_SCANCODE_S])};
        in.move.sprint = k[SDL_SCANCODE_LSHIFT];
        in.move.crouch = k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_C];
        in.move.jump = k[SDL_SCANCODE_SPACE];
        in.rotateHeld = k[SDL_SCANCODE_R];
    }
    return in;
}

void App::frame(float dt, const Input& in) {
    clock_ += dt;
    if (in.menu) setMenu(!menu_);
    if (in.back) setMenu(!menu_);
    if (in.stats) user_.showStats = !user_.showStats;
    if (in.fullscreen) setFullscreen(!user_.fullscreen);
    if (in.reset) reset();
    if (in.view) player_->toggleView();
    if (in.slow) { slow_ = !slow_; say(slow_ ? "Slow motion on" : "Slow motion off"); }
    if (in.materialKey >= 0) { mat_ = in.materialKey; say(objectName(describe(item_, static_cast<MaterialId>(mat_), scale_))); }

    const bool holding = grabber_->held() != kNoObject;
    if (in.rotateHeld && holding) grabber_->rotate(in.look.x * 1.6f, in.look.y * 1.6f, glm::inverse(glm::angleAxis(player_->yaw(), glm::vec3(0, 1, 0))) * player_->camera(1, 1).rot);
    else player_->look(in.look.x, in.look.y);
    if (in.wheel != 0) {
        if (holding) grabber_->scroll(in.wheel);
        else {
            const int n = static_cast<int>(spawnCatalogue().size());
            item_ = ((item_ + (in.wheel > 0 ? -1 : 1)) % n + n) % n;
            say(objectName(describe(item_, static_cast<MaterialId>(mat_), scale_)));
        }
    }
    const Grabber::Aim now = aim(alpha_);
    if (in.throwIt) {
        if (holding) grabber_->throwObject(now.dir);
        else grabber_->grab(now, player_->yaw());
    }
    if (in.grab) {
        if (holding) grabber_->release();
        else grabber_->grab(now, player_->yaw());
    }
    if (in.spawn && spawnAt(*physics_, item_, static_cast<MaterialId>(mat_), scale_, now.eye, now.dir, player_->yaw()) == kNoObject) say("No room for more objects");
    if (in.remove) if (auto hit = grabber_->look(now)) { if (hit->object == grabber_->held()) grabber_->forget(); physics_->remove(hit->object); }

    // Physics runs in fixed steps. The leftover time decides how far to blend between the last two.
    PhysicsSettings want = phys_;
    if (slow_) want.timeScale *= 0.2f;
    if (!(want == physics_->settings())) physics_->apply(want);
    bank_ += dt * want.timeScale;
    const uint64_t t0 = SDL_GetPerformanceCounter();
    int steps = 0;
    while (bank_ >= Physics::kStep && steps < 5) {
        player_->step(in.move);
        grabber_->step(aim(1), player_->yaw());
        physics_->step();
        bank_ -= Physics::kStep;
        ++steps;
    }
    if (steps == 5) bank_ = 0;                                            // too slow to keep up: drop time, do not spiral
    if (steps) physMs_ += (static_cast<float>(SDL_GetPerformanceCounter() - t0) * 1000.0f / static_cast<float>(SDL_GetPerformanceFrequency()) - physMs_) * 0.1f;
    alpha_ = std::clamp(bank_ / Physics::kStep, 0.0f, 1.0f);
    player_->update(dt);
    if (dayCycle_) hour_ += dt * want.timeScale / 60.0f;                  // one game hour a minute
    if (hour_ >= 24) hour_ -= 24;

    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    if (!opt_.captureDir.empty()) ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
    ImGui::NewFrame();
    drawHud(dt);
    if (menu_) drawMenu();
    ImGui::Render();
    renderer_->apply(user_.gfx);

    if (in.shot) {
        const std::string path = prefDir_ + "screenshot_" + std::to_string(SDL_GetTicks()) + ".png";
        renderer_->requestScreenshot(path);
        say("Saved " + path);
    }
    items_.clear();
    collect(items_, alpha_);
    const Camera cam = player_->camera(alpha_, glm::radians(user_.fov) * 0.72f);
    renderer_->draw({cam.pos, cam.rot, cam.fovY, sunDirection(), clock_}, items_);
}

int App::run() {
    if (!opt_.captureDir.empty()) return capture();
    uint64_t last = SDL_GetPerformanceCounter();
    while (running_) {
        const uint64_t t = SDL_GetPerformanceCounter();
        const float dt = std::min(0.25f, static_cast<float>(t - last) / static_cast<float>(SDL_GetPerformanceFrequency()));
        last = t;
        frameTimes_.push_back(dt);
        float sum = 0;
        for (float f : frameTimes_) sum += f;
        if (sum > 0.5f) {
            fps_ = static_cast<float>(frameTimes_.size()) / sum;
            worst_ = *std::max_element(frameTimes_.begin(), frameTimes_.end()) * 1000.0f;
            frameTimes_.clear();
        }
        messageTime_ = std::max(0.0f, messageTime_ - dt);
        frame(dt, readInput());
    }
    return 0;
}

static MeshId meshFor(ShapeKind k) {
    switch (k) {
    case ShapeKind::Box: return MeshId::Box;
    case ShapeKind::Sphere: return MeshId::Sphere;
    case ShapeKind::Cylinder: return MeshId::Cylinder;
    case ShapeKind::Barrel: return MeshId::Barrel;
    case ShapeKind::Rock: return MeshId::Rock;
    }
    return MeshId::Box;
}

void App::collect(std::vector<DrawItem>& out, float alpha) const {
    const ObjectId held = grabber_->held();
    const auto look = held == kNoObject && !menu_ ? grabber_->look(aim(alpha)) : std::nullopt;
    const auto& objs = physics_->objects();
    for (ObjectId i = 0; i < objs.size(); ++i) {
        const Object& o = objs[i];
        if (!o.alive) continue;
        const Material& m = material(o.desc.mat);
        DrawItem d;
        d.mesh = meshFor(o.desc.shape);
        d.pos = glm::mix(o.prev.pos, o.curr.pos, alpha);
        d.rot = glm::slerp(o.prev.rot, o.curr.rot, alpha);
        d.size = o.desc.size;
        const float smallest = std::min({d.size.x, d.size.y, d.size.z});
        d.bevel = o.desc.shape == ShapeKind::Box ? std::max(0.001f, std::min(m.bevel, smallest * 0.12f)) : 0;
        d.surface = o.desc.surface >= 0 ? o.desc.surface : static_cast<int>(o.desc.mat);
        if (d.surface == static_cast<int>(Surface::Brick) && smallest < 0.2f) d.surface = static_cast<int>(Surface::Clay);
        d.tint = o.desc.tint;
        d.metallic = d.surface == static_cast<int>(Surface::Steel) ? 1.0f : 0.0f;
        d.glass = o.desc.mat == MaterialId::Glass;
        // Whole eighths keep board edges lined up; the pattern still differs from object to object.
        d.offset = o.desc.dynamic ? static_cast<float>((i * 7u) % 16u) / 16.0f : 0;
        if (!o.desc.dynamic) d.offset = static_cast<float>((i * 5u) % 4u) * 0.25f;
        if (o.desc.surface == static_cast<int>(Surface::Asphalt) || o.desc.surface == static_cast<int>(Surface::Dirt)) d.offset = 0;
        if (o.desc.dynamic && d.surface == static_cast<int>(Surface::Clay)) d.tint *= 0.82f + 0.045f * static_cast<float>((i * 13u) % 8u);
        if (o.desc.dynamic && d.surface == static_cast<int>(Surface::Wood)) d.tint *= 0.86f + 0.035f * static_cast<float>((i * 11u) % 8u);
        if (look && look->object == i) d.glow = 0.55f;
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
    for (const Physics::Rope& r : physics_->ropes()) {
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
    if (player_->bodyVisible()) drawAvatar(out, alpha);
}

// A worker figure posed from the walk cycle: hips, knees, shoulders and elbows are worked out every frame.
void App::drawAvatar(std::vector<DrawItem>& out, float alpha) const {
    const glm::vec3 up(0, 1, 0), X(1, 0, 0);
    const glm::quat face = glm::angleAxis(player_->bodyYaw(), up);
    const glm::vec3 v = player_->velocity();
    const float speed = glm::length(glm::vec2(v.x, v.z)), go = std::clamp(speed / 3.8f, 0.0f, 1.0f), run = std::clamp((speed - 3.8f) / 3.0f, 0.0f, 1.0f);
    const float s = player_->stride(), crouch = player_->crouchAmount();
    const bool air = !player_->onGround(), carry = grabber_->held() != kNoObject;
    const glm::vec3 feet = player_->feet(alpha);
    const float bob = std::abs(std::cos(s)) * 0.035f * go;
    const float thigh = 0.43f, shin = 0.43f;
    const float bend = crouch * 1.05f;                                    // half the knee angle when crouched
    const float hipY = 0.09f + (thigh + shin) * std::cos(bend) + bob - 0.02f * go;
    const glm::vec3 hip = feet + up * hipY;
    const glm::quat lean = face * glm::angleAxis(-(0.05f * go + 0.13f * run + 0.42f * crouch), X);

    auto part = [&](glm::vec3 pos, glm::quat rot, glm::vec3 size, float round, glm::vec3 tint, Surface surf = Surface::Fabric, float rough = 1.0f) {
        DrawItem d;
        d.mesh = MeshId::SoftBox;
        d.pos = pos;
        d.rot = rot;
        d.size = size;
        d.bevel = std::min(round, std::min({size.x, size.y, size.z}) * 0.499f);
        d.surface = static_cast<int>(surf);
        d.tint = tint;
        d.roughness = rough;
        out.push_back(d);
    };
    auto limb = [&](glm::vec3 from, glm::quat rot, float len, float wide, glm::vec3 tint, Surface surf = Surface::Fabric) {
        const glm::vec3 to = from + rot * glm::vec3(0, -len, 0);
        part((from + to) * 0.5f, rot, {wide, len + wide * 0.8f, wide}, wide * 0.48f, tint, surf);
        return to;
    };
    const glm::vec3 vest(0.95f, 0.27f, 0.03f), strip(0.86f, 0.90f, 0.78f), trousers(0.07f, 0.09f, 0.14f), shirt(0.12f, 0.15f, 0.21f), skin(0.62f, 0.40f, 0.29f),
        glove(0.10f, 0.09f, 0.08f), helmet(1.0f, 0.78f, 0.08f);

    for (float side : {-1.0f, 1.0f}) {
        const float ph = s + (side > 0 ? 3.14159265f : 0.0f);
        float swing = std::sin(ph) * (0.52f + 0.28f * run) * go, knee = std::max(0.0f, std::cos(ph)) * (0.75f + 0.65f * run) * go;
        if (air) { swing = side > 0 ? 0.55f : -0.15f; knee = side > 0 ? 0.95f : 0.45f; }
        const glm::quat a = face * glm::angleAxis(swing + bend, X), b = a * glm::angleAxis(-(knee + 2 * bend), X);
        const glm::vec3 k = limb(hip + face * glm::vec3(side * 0.095f, -0.02f, 0), a, thigh, 0.155f, trousers);
        const glm::vec3 ankle = limb(k, b, shin, 0.125f, trousers);
        const glm::quat foot = face * glm::angleAxis(go * (std::sin(ph) * 0.25f - knee * 0.35f), X);
        part(ankle + foot * glm::vec3(0, -0.025f, -0.055f), foot, {0.105f, 0.11f, 0.27f}, 0.045f, {0.16f, 0.10f, 0.06f}, Surface::PaintedSmooth, 1.4f);
    }
    auto on = [&](glm::vec3 p) { return hip + lean * p; };
    part(on({0, 0.02f, 0}), lean, {0.33f, 0.20f, 0.21f}, 0.09f, trousers);
    part(on({0, 0.31f, 0}), lean, {0.39f, 0.50f, 0.245f}, 0.10f, vest);
    part(on({0, 0.20f, 0}), lean, {0.396f, 0.050f, 0.251f}, 0.024f, strip, Surface::Fabric, 0.6f);
    for (float side : {-1.0f, 1.0f}) part(on({side * 0.105f, 0.36f, 0}), lean, {0.045f, 0.36f, 0.253f}, 0.02f, strip, Surface::Fabric, 0.6f);
    part(on({0, 0.60f, 0}), lean, {0.115f, 0.13f, 0.115f}, 0.055f, skin);

    const glm::quat headRot = glm::angleAxis(player_->bodyYaw() + std::clamp(std::remainder(player_->yaw() - player_->bodyYaw(), 6.2831853f), -1.0f, 1.0f), up)
                            * glm::angleAxis(std::clamp(player_->pitch(), -0.7f, 0.6f) * 0.7f, X);
    const glm::vec3 head = on({0, 0.725f, 0});
    part(head, headRot, {0.165f, 0.225f, 0.195f}, 0.080f, skin);
    part(head + headRot * glm::vec3(0, 0.075f, 0.008f), headRot, {0.235f, 0.155f, 0.275f}, 0.077f, helmet, Surface::Plastic);
    part(head + headRot * glm::vec3(0, 0.030f, -0.055f), headRot, {0.215f, 0.022f, 0.25f}, 0.010f, helmet, Surface::Plastic);
    part(head + headRot * glm::vec3(0, -0.012f, -0.092f), headRot, {0.150f, 0.050f, 0.030f}, 0.014f, {0.04f, 0.05f, 0.06f}, Surface::PaintedSmooth, 0.3f);

    for (float side : {-1.0f, 1.0f}) {
        const float ph = s + (side > 0 ? 0.0f : 3.14159265f);
        float swing = std::sin(ph) * (0.42f + 0.38f * run) * go + 0.04f, elbow = 0.22f + 0.30f * go + 0.75f * run;
        if (air) { swing = 0.35f; elbow = 0.7f; }
        glm::quat base = lean;
        if (carry) { swing = 1.0f + player_->pitch() * 0.8f; elbow = 0.55f; base = glm::angleAxis(player_->yaw(), up); }
        const glm::quat a = base * glm::angleAxis(side * (carry ? -0.10f : 0.10f), glm::vec3(0, 0, 1)) * glm::angleAxis(swing, X), b = a * glm::angleAxis(elbow, X);
        const glm::vec3 e = limb(on({side * 0.235f, 0.49f, 0}), a, 0.275f, 0.105f, shirt);
        const glm::vec3 w = limb(e, b, 0.255f, 0.085f, shirt);
        part(w + b * glm::vec3(0, -0.055f, 0), b, {0.080f, 0.135f, 0.065f}, 0.032f, glove);
    }
}

// A scripted tour used for testing: drives the real game through its inputs and saves pictures.
int App::capture() {
    int number = 0;
    const std::string dir = opt_.captureDir + "/";
    auto play = [&](int frames, Input in = {}) {
        for (int i = 0; i < frames; ++i) {
            SDL_PumpEvents();
            frame(1.0f / 60.0f, in);
            in.grab = in.throwIt = in.view = in.spawn = in.remove = in.slow = in.reset = in.menu = false;
            in.materialKey = -1;
        }
    };
    // Advances the world without drawing, because drawing is slow on test machines.
    auto skip = [&](int n, const MoveInput& m = {}) {
        for (int i = 0; i < n; ++i) { player_->step(m); grabber_->step(aim(1), player_->yaw()); physics_->step(); player_->update(Physics::kStep); }
    };
    auto shot = [&](const char* name) {
        messageTime_ = 0;
        char path[512];
        SDL_snprintf(path, sizeof path, "%s%02d_%s.png", dir.c_str(), ++number, name);
        renderer_->requestScreenshot(path);
        play(1);
        SDL_Log("saved %s", path);
    };
    auto stand = [&](glm::vec3 p, float yaw, float pitch) { player_->teleport(p, yaw, pitch); skip(8); };
    const char* only = SDL_getenv("FRACTURE_SHOTS");
    auto want = [&](const char* n) { return !only || SDL_strstr(only, n); };

    if (want("start")) shot("start");
    if (want("third")) {
        player_->setThirdPerson(true);
        MoveInput m;
        m.move = {0.3f, 1};
        skip(40, m);
        shot("third_person_walk");
        player_->setThirdPerson(false);
    }
    if (want("samples")) { stand({0, 0.05f, -0.8f}, 0, -0.18f); shot("materials"); }
    if (want("crates")) { stand({6.5f, 0.05f, 6.5f}, -0.75f, -0.05f); shot("crates"); }
    if (want("bricks")) { stand({-9.2f, 0.05f, 5.4f}, 0.55f, -0.25f); shot("bricks_and_drums"); }
    if (want("grab")) {
        reset();
        player_->setThirdPerson(true);
        stand({9.45f, 0.05f, 5.6f}, 0, -0.10f);   // the camera looks over the right shoulder
        Input in;
        in.grab = true;
        // Aim at the top crate, then lift it.
        const glm::vec3 to = glm::vec3(10, 3.55f, 3) - player_->eye(1);
        player_->look(0, std::atan2(to.y, -to.z) - player_->pitch());
        play(1, in);
        SDL_Log("holding: %s", grabber_->held() == kNoObject ? "nothing" : physics_->get(grabber_->held())->desc.name);
        player_->look(0.5f, -0.35f);
        skip(50);
        shot("holding_crate");
        player_->setThirdPerson(false);
        grabber_->release();
    }
    if (want("throw")) {
        reset();
        stand({10, 0.05f, 9.5f}, 0, 0.10f);
        const ObjectId ball = spawnAt(*physics_, 8, MaterialId::Steel, 1.0f, player_->eye(1), {0, 0, -1}, 0);
        physics_->bodies().SetLinearVelocity(physics_->get(ball)->body, {0, 1.5f, -17});
        skip(26);
        shot("impact");
        skip(150);
        shot("after_impact");
    }
    if (want("dusk")) { reset(); hour_ = 18.1f; stand({-3, 0.05f, 16}, -0.35f, -0.03f); shot("evening"); hour_ = 9.4f; }
    if (want("dock")) { stand({-6, 0.05f, -1.5f}, 0.62f, -0.02f); shot("loading_dock"); }
    if (want("menu")) {
        stand({0, 0.05f, 11}, 0, -0.06f);
        menu_ = true;
        for (auto [pg, n] : {std::pair{Page::Spawn, "menu_spawn"}, std::pair{Page::Physics, "menu_physics"}, std::pair{Page::Graphics, "menu_graphics"},
                             std::pair{Page::World, "menu_world"}, std::pair{Page::Controls, "menu_controls"}}) {
            page_ = pg;
            play(1);
            shot(n);
        }
        menu_ = false;
    }
    SDL_Log("validation messages: %d, card: %s", renderer_->validationMessages(), renderer_->gpuName());
    return renderer_->validationMessages() ? 2 : 0;
}
} // namespace fr
