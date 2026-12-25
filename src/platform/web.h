#pragma once
// The few things the game asks of the web page around it. The page side is in web/shell.html.
#include <string>

namespace fr::web {
bool openCanvas();                       // creates the WebGL 2 context
void canvasSize(int& cssW, int& cssH, float& pixels);   // size on the page, and screen pixels per page pixel
void captureMouse(bool on);              // hides and holds the pointer, if the browser allows it
bool mouseCaptured();
void fullscreen(bool on);
bool isFullscreen();
std::string load(const char* key);       // kept in this browser only; empty when missing or refused
bool store(const char* key, const std::string& value);   // false when the browser refuses to keep it
void home();                             // shows the home page over the game
void progress(float share);              // loading bar; 1 removes it
void fail(const std::string& message);
}
