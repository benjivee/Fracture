#pragma once
// The few things the game asks of the web page around it. The page side is in web/shell.html.
#include <string>
#include <vector>

namespace fr::web {
bool openCanvas();                       // creates the WebGL 2 context
void canvasSize(int& cssW, int& cssH, float& pixels);   // size on the page, and screen pixels per page pixel
void captureMouse(bool on);              // hides and holds the pointer, if the browser allows it
bool mouseCaptured();
void fullscreen(bool on);
bool isFullscreen();
std::string load(const char* key);       // kept in this browser only; empty when missing or refused
bool store(const char* key, const std::string& value);   // false when the browser refuses to keep it
// Asks for a few words on the page itself. The answer comes later through fr_named, null when there is none.
void askName(const char* title, const char* value, const char* yes);
// The saved recordings, kept by the browser: see `films` in web/shell.html. The answers come through fr_film, fr_film_done and fr_film_read.
bool filmsKept();                        // false when the browser refuses
void filmSave(const char* name, float seconds, const std::vector<unsigned char>& data, const std::vector<unsigned char>& picture);
void filmOpen(double id);
void filmRename(double id, const char* name);
void filmDelete(double id);
void keysChanged(const std::string& walking, const std::string& labels);      // the page lets these work with Ctrl, and shows them on the home page
void home();                             // shows the home page over the game
void progress(float share);              // loading bar; 1 removes it
void fail(const std::string& message);
}
