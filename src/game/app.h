#pragma once
// Ties everything together: window, input, fixed-step simulation, drawing.
#include "game/yard.h"
#include "platform/input.h"
#include "render/renderer.h"
#include "tools/grabber.h"
#include "tools/spawner.h"
#include <string>

struct SDL_Window;
struct ImFont;

namespace fr {

struct Options {
    bool validate = false;
    std::string captureDir;     // when set, runs a scripted tour, saves pictures and exits
    int width = 1600, height = 900;
};

struct UserSettings {
    GraphicsSettings gfx;
    float fov = 75, sensitivity = 1.0f;
    bool showStats = true, invertY = false, fullscreen = false;
};

class App {
public:
    explicit App(const Options& o);
    ~App();
    int run();

private:
    enum class Page { Spawn, Physics, Graphics, World, Controls };
    void frame(float dt, const Input& in);
    Input readInput();
    void collect(std::vector<DrawItem>& out, float alpha) const;
    void drawAvatar(std::vector<DrawItem>& out, float alpha) const;
    Grabber::Aim aim(float alpha) const;
    glm::vec3 sunDirection() const;
    void setMenu(bool open);
    void setFullscreen(bool on);
    void reset();
    void say(std::string text);
    int capture();
    void load();
    void save() const;
    // hud.cpp
    void styleUi();
    void drawHud(float dt);
    void drawMenu();

    Options opt_;
    UserSettings user_;
    SDL_Window* window_ = nullptr;
    std::unique_ptr<Renderer> renderer_;
    std::unique_ptr<Physics> physics_;
    std::unique_ptr<Player> player_;
    std::unique_ptr<Grabber> grabber_;
    PhysicsSettings phys_;
    ImFont* font_ = nullptr;

    bool running_ = true, menu_ = false, slow_ = false, focused_ = true;
    Page page_ = Page::Spawn;
    int item_ = 0, mat_ = 2;
    float scale_ = 1.0f, hour_ = 9.4f, clock_ = 0, bank_ = 0, alpha_ = 1, fps_ = 60, worst_ = 0, physMs_ = 0;
    bool dayCycle_ = false;
    std::string message_;
    float messageTime_ = 0;
    std::string prefDir_;
    std::vector<DrawItem> items_;
    std::vector<float> frameTimes_;
};
} // namespace fr
