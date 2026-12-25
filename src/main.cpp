#include "game/app.h"
#include "platform/web.h"
#include <emscripten.h>

static fr::App* gApp = nullptr;

template <class F> static void guarded(F f) {
    try { f(); }
    catch (const std::exception& e) { emscripten_cancel_main_loop(); fr::web::fail(e.what()); }
}

// Called by the page in web/shell.html.
extern "C" {
EMSCRIPTEN_KEEPALIVE void fr_key(const char* code, int down) { if (gApp) gApp->onKey(code, down); }
EMSCRIPTEN_KEEPALIVE void fr_look(float dx, float dy) { if (gApp) gApp->onLook(dx, dy); }
EMSCRIPTEN_KEEPALIVE void fr_point(float x, float y) { if (gApp) gApp->onPoint(x, y); }
EMSCRIPTEN_KEEPALIVE void fr_button(int b, int down) { if (gApp) gApp->onButton(b, down); }
EMSCRIPTEN_KEEPALIVE void fr_wheel(float notches) { if (gApp) gApp->onWheel(notches); }
EMSCRIPTEN_KEEPALIVE void fr_menu(int open) { if (gApp) gApp->setMenu(open); }
EMSCRIPTEN_KEEPALIVE void fr_start() { if (gApp) gApp->start(); }
EMSCRIPTEN_KEEPALIVE void fr_open(int screen) { if (gApp) gApp->openFromHome(static_cast<fr::App::Door>(screen)); }   // from the home page
EMSCRIPTEN_KEEPALIVE void fr_named(const char* name) { if (gApp) gApp->named(name); }
EMSCRIPTEN_KEEPALIVE void fr_film(double id, const char* name, float seconds, double bytes, const uint8_t* picture) { if (gApp) gApp->filmListed(id, name, seconds, bytes, picture); }
EMSCRIPTEN_KEEPALIVE void fr_film_done(int ok) { if (gApp) gApp->filmDone(ok); }
EMSCRIPTEN_KEEPALIVE void fr_film_read(const uint8_t* data, int n) { guarded([&] { if (gApp) gApp->filmRead(data, static_cast<size_t>(n)); }); }
EMSCRIPTEN_KEEPALIVE void fr_blur() { if (gApp) gApp->releaseKeys(); }
EMSCRIPTEN_KEEPALIVE const char* fr_state() { static std::string s; s = gApp ? gApp->state() : "{}"; return s.c_str(); }
EMSCRIPTEN_KEEPALIVE void fr_unfreeze() { if (gApp) gApp->unfreeze(); }
EMSCRIPTEN_KEEPALIVE void fr_scene(const char* name) { guarded([&] { if (gApp) gApp->scene(name); }); }   // fixed views, for testing
}

int main() {
    guarded([] {
        if (!fr::web::openCanvas()) throw std::runtime_error("This browser did not provide WebGL 2, which the game needs. Check that hardware acceleration is on, then reload.");
        if (!fr::Sound::matches()) throw std::runtime_error("The sounds do not fit this version of the game. Reload the page.");
        gApp = new fr::App();
        emscripten_set_main_loop([] { guarded([] { gApp->tick(); }); }, 0, false);
    });
}
