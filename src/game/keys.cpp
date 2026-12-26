#include "game/keys.h"
#include <algorithm>
#include <sstream>

namespace fr::keys {
const std::vector<Action>& actions() {
    static const std::vector<Action> all{
        {"W", "KeyW", "Walk forward, drive", "Moving"}, {"S", "KeyS", "Walk back, brake", nullptr}, {"A", "KeyA", "Walk left, steer", nullptr}, {"D", "KeyD", "Walk right, steer", nullptr},
        {"Space", "Space", "Jump. Hand brake, fly up", nullptr}, {"Shift", "ShiftLeft", "Sprint. Boost, fly down", nullptr}, {"Ctrl", "ControlLeft", "Crouch, dive (a tap is enough)", nullptr}, {"V", "KeyV", "Crouch while held", nullptr},
        {"E", "KeyE", "Pick up, drop, press a button, get in and out", "Hands and tools"}, {"F", "KeyF", "Use the tool, throw (same as a click)", nullptr}, {"Q", "KeyQ", "Tools, objects, vehicles, recording", nullptr},
        {"R", "KeyR", "Set off, reel in, turn a piece, back on the wheels", nullptr}, {"B", "KeyB", "Set off charges, with any tool in hand", nullptr}, {"Z", "KeyZ", "Spawn", nullptr}, {"X", "KeyX", "Delete an object or a part", nullptr},
        {"[", "BracketLeft", "The shape before", nullptr}, {"]", "BracketRight", "The next shape", nullptr},
        {"C", "KeyC", "Camera: eyes, behind, front", "Looking"}, {"Up", "ArrowUp", "Look up", nullptr}, {"Down", "ArrowDown", "Look down", nullptr}, {"Left", "ArrowLeft", "Look left", nullptr}, {"Right", "ArrowRight", "Look right", nullptr},
        {"M", "KeyM", "Map: click a place to go there", "The game"}, {"T", "KeyT", "Slow motion", nullptr}, {"Y", "KeyY", "Watch the last minute again", nullptr}, {"G", "KeyG", "Hold: rebuild everything, start a challenge again", nullptr},
        {"J", "KeyJ", "Challenges and awards", nullptr}, {"H", "KeyH", "Show or hide FPS", nullptr}};
    return all;
}
namespace {
std::vector<std::string>& mine() {
    static std::vector<std::string> v = [] { std::vector<std::string> k; for (const Action& a : actions()) k.push_back(a.code); return k; }();
    return v;
}
int usualOf(const std::string& code) {
    const auto& all = actions();
    const auto at = std::find_if(all.begin(), all.end(), [&](const Action& a) { return code == a.code; });
    return at == all.end() ? -1 : static_cast<int>(at - all.begin());
}
}

std::string plain(const std::string& c) { return c == "ShiftRight" ? "ShiftLeft" : c == "ControlRight" ? "ControlLeft" : c; }
const std::string& bound(int a) { return mine()[static_cast<size_t>(a)]; }
int user(const std::string& code) {
    const auto at = std::find(mine().begin(), mine().end(), plain(code));
    return at == mine().end() ? -1 : static_cast<int>(at - mine().begin());
}
bool changed() { for (size_t i = 0; i < mine().size(); ++i) if (mine()[i] != actions()[i].code) return true; return false; }
void reset() { for (size_t i = 0; i < mine().size(); ++i) mine()[i] = actions()[i].code; }

const char* refuse(const std::string& c) {
    if (c == "Tab" || c == "Escape") return "always opens and closes the menu";
    if (c.size() == 6 && c.starts_with("Digit") && c[5] >= '1' && c[5] <= '6') return "always chooses a set of tools";
    if (c.empty() || c.starts_with("Alt") || c.starts_with("Meta") || c == "CapsLock" || c == "NumLock" || c == "ScrollLock" || c == "ContextMenu" || c == "PrintScreen" || c == "Unidentified"
        || (c[0] == 'F' && c.size() > 1 && c[1] >= '1' && c[1] <= '9') || c.starts_with("Browser") || c.starts_with("Launch") || c.starts_with("Audio") || c.starts_with("Media") || c.starts_with("Brightness") || c == "Power" || c == "ZoomToggle")
        return "belongs to the computer or the browser";
    return nullptr;
}
void bind(int a, const std::string& code) {
    const std::string to = plain(code);
    if (a < 0 || a >= static_cast<int>(mine().size()) || refuse(to)) return;
    if (const int other = user(to); other >= 0) mine()[static_cast<size_t>(other)] = mine()[static_cast<size_t>(a)];
    mine()[static_cast<size_t>(a)] = to;
}
std::string usual(const std::string& code) {
    const std::string c = plain(code);
    if (const int a = user(c); a >= 0) return actions()[static_cast<size_t>(a)].code;
    return usualOf(c) >= 0 ? std::string() : c;                                                  // a key that was given up does nothing
}

std::string save() {
    std::string out;
    for (size_t i = 0; i < mine().size(); ++i) if (mine()[i] != actions()[i].code) out += std::string(actions()[i].code) + ' ' + mine()[i] + '\n';
    return out;
}
void load(const std::string& kept) {
    reset();
    std::vector<std::string> next = mine();
    std::istringstream in(kept);
    std::string from, to;
    while (in >> from >> to) if (const int a = usualOf(from); a >= 0 && !refuse(to) && to.size() < 24) next[static_cast<size_t>(a)] = plain(to);
    for (size_t i = 0; i < next.size(); ++i) for (size_t j = 0; j < i; ++j) if (next[i] == next[j]) return;      // two things on one key: rather the usual ones
    mine() = next;
}

std::string name(const std::string& c) {
    if (c.starts_with("Key")) return c.substr(3);
    if (c.starts_with("Digit")) return c.substr(5);
    if (c.starts_with("Numpad")) { const std::string r = c.substr(6); return "Num " + (r == "Add" ? "+" : r == "Subtract" ? "-" : r == "Multiply" ? "*" : r == "Divide" ? "/" : r == "Decimal" ? "." : r); }
    static constexpr std::pair<const char*, const char*> known[] = {{"ShiftLeft", "Shift"}, {"ControlLeft", "Ctrl"}, {"ArrowUp", "Up"}, {"ArrowDown", "Down"}, {"ArrowLeft", "Left"}, {"ArrowRight", "Right"},
        {"BracketLeft", "["}, {"BracketRight", "]"}, {"Semicolon", ";"}, {"Quote", "'"}, {"Backquote", "`"}, {"Comma", ","}, {"Period", "."}, {"Slash", "/"}, {"Backslash", "\\"}, {"Minus", "-"}, {"Equal", "="}, {"IntlBackslash", "<"}};
    for (auto [code, n] : known) if (c == code) return n;
    return c;                                                                                    // Space, Enter, Backspace, Home, Delete
}
std::string word(const std::string& text) {
    std::string out;
    for (size_t i = 0; i < text.size(); ++i) {
        const size_t end = text[i] == '{' ? text.find('}', i) : std::string::npos;
        if (end == std::string::npos) { out += text[i]; continue; }
        const std::string token = text.substr(i + 1, end - i - 1);
        const auto& all = actions();
        const auto at = std::find_if(all.begin(), all.end(), [&](const Action& a) { return token == a.token; });
        out += at == all.end() ? token : name(bound(static_cast<int>(at - all.begin())));
        i = end;
    }
    return out;
}
std::string walking() { std::string out; for (int i = 0; i < 6; ++i) out += bound(i) + ' '; return out; }
std::string labels() { std::string out; for (size_t i = 0; i < mine().size(); ++i) out += std::string(actions()[i].token) + '=' + name(mine()[i]) + '\n'; return out; }
}
