#pragma once
// Which key does what. The game itself only ever hears of the usual keys: what the player presses is turned into the usual key
// for the same thing first. So the replay, the driving and the tools need not know that a key was changed.
#include <string>
#include <vector>

namespace fr::keys {
struct Action {
    const char* token;                                       // the usual key, the way hints write it: {E}
    const char* code;                                        // its name in the browser
    const char* about;
    const char* group;                                       // the heading above it, or null for the same as before
};
const std::vector<Action>& actions();
void load(const std::string& kept);                          // from save(); whatever makes no sense is left out
std::string save();                                          // only what was changed; empty when nothing was
const std::string& bound(int action);                        // the browser's name of its key
bool changed();
void reset();
int user(const std::string& code);                           // the action that has this key, or -1
const char* refuse(const std::string& code);                 // why a key cannot be chosen, or null
void bind(int action, const std::string& code);              // whoever had that key gets the old one of this action
std::string plain(const std::string& code);                  // left and right Shift and Ctrl count as one
std::string usual(const std::string& code);                  // what the game hears; empty for a key that does nothing any more
std::string name(const std::string& code);                   // "KeyE" is "E" to the player
std::string word(const std::string& text);                   // a hint with {E} in it, with the player's own key there
std::string walking();                                       // the keys that go on working while Ctrl is held
std::string labels();                                        // "E=K\n" for every action, for the home page
}
