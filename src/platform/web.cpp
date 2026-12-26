#include "platform/web.h"
#include <emscripten.h>
#include <emscripten/html5.h>
#include <cstdlib>

EM_JS(int, js_width, (), { return document.getElementById('canvas').clientWidth; });
EM_JS(int, js_height, (), { return document.getElementById('canvas').clientHeight; });
EM_JS(void, js_capture, (int on), { Module.captureMouse(!!on); });
EM_JS(int, js_captured, (), { return document.pointerLockElement ? 1 : 0; });
EM_JS(void, js_fullscreen, (int on), { Module.fullscreen(!!on); });
EM_JS(int, js_isfull, (), { return document.fullscreenElement ? 1 : 0; });
EM_JS(char*, js_load, (const char* k), { let v = ""; try { v = localStorage.getItem(UTF8ToString(k)) || ""; } catch (e) {} return stringToNewUTF8(v); });
EM_JS(int, js_store, (const char* k, const char* v), { try { localStorage.setItem(UTF8ToString(k), UTF8ToString(v)); return 1; } catch (e) { return 0; } });
EM_JS(void, js_ask, (const char* t, const char* v, const char* y), { Module.askName(UTF8ToString(t), UTF8ToString(v), UTF8ToString(y)); });
EM_JS(int, js_films, (), { return Module.films.ok ? 1 : 0; });
EM_JS(void, js_film_save, (const char* name, float s, const unsigned char* d, int n, const unsigned char* p, int m), { Module.films.save(UTF8ToString(name), s, HEAPU8.slice(d, d + n), HEAPU8.slice(p, p + m)); });
EM_JS(void, js_film_open, (double id), { Module.films.open(id); });
EM_JS(void, js_film_rename, (double id, const char* name), { Module.films.rename(id, UTF8ToString(name)); });
EM_JS(void, js_film_delete, (double id), { Module.films.remove(id); });
EM_JS(void, js_keys, (const char* w, const char* l), { Module.keysChanged(UTF8ToString(w), UTF8ToString(l)); });
EM_JS(void, js_home, (), { Module.home(); });
EM_JS(void, js_progress, (float p), { Module.progress(p); });
EM_JS(void, js_fail, (const char* m), { Module.fail(UTF8ToString(m)); });

namespace fr::web {
bool openCanvas() {
    EmscriptenWebGLContextAttributes a;
    emscripten_webgl_init_context_attributes(&a);
    a.majorVersion = 2;
    a.alpha = a.depth = a.stencil = a.antialias = false;     // the game keeps its own depth and smoothing
    a.powerPreference = EM_WEBGL_POWER_PREFERENCE_HIGH_PERFORMANCE;
    const auto c = emscripten_webgl_create_context("#canvas", &a);
    return c > 0 && emscripten_webgl_make_context_current(c) == EMSCRIPTEN_RESULT_SUCCESS;
}
void canvasSize(int& w, int& h, float& pixels) {
    w = js_width();
    h = js_height();
    pixels = static_cast<float>(emscripten_get_device_pixel_ratio());
    if (static_cast<float>(w) * pixels > 1920) pixels = 1920.0f / static_cast<float>(w);   // more would only cost speed
    const int pw = static_cast<int>(static_cast<float>(w) * pixels), ph = static_cast<int>(static_cast<float>(h) * pixels);
    int cw = 0, ch = 0;
    emscripten_get_canvas_element_size("#canvas", &cw, &ch);
    if (pw > 0 && ph > 0 && (cw != pw || ch != ph)) emscripten_set_canvas_element_size("#canvas", pw, ph);
}
void captureMouse(bool on) { js_capture(on); }
bool mouseCaptured() { return js_captured(); }
void fullscreen(bool on) { js_fullscreen(on); }
bool isFullscreen() { return js_isfull(); }
std::string load(const char* key) { char* c = js_load(key); std::string s = c; std::free(c); return s; }
bool store(const char* key, const std::string& v) { return js_store(key, v.c_str()) != 0; }
void askName(const char* title, const char* value, const char* yes) { js_ask(title, value, yes); }
bool filmsKept() { return js_films() != 0; }
void filmSave(const char* name, float s, const std::vector<unsigned char>& d, const std::vector<unsigned char>& p) { js_film_save(name, s, d.data(), static_cast<int>(d.size()), p.data(), static_cast<int>(p.size())); }
void filmOpen(double id) { js_film_open(id); }
void filmRename(double id, const char* name) { js_film_rename(id, name); }
void filmDelete(double id) { js_film_delete(id); }
void keysChanged(const std::string& w, const std::string& l) { js_keys(w.c_str(), l.c_str()); }
void home() { js_home(); }
void progress(float share) { js_progress(share); }
void fail(const std::string& m) { js_fail(m.c_str()); }
} // namespace fr::web
