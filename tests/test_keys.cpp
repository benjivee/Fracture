// Changing the keys: what is pressed becomes the usual key for the same thing, no two things share a key, and it is all remembered.
#include "game/keys.h"
#include <doctest.h>
#include <set>
using namespace fr;

namespace {
int of(const char* token) { const auto& a = keys::actions(); for (size_t i = 0; i < a.size(); ++i) if (std::string(a[i].token) == token) return static_cast<int>(i); return -1; }
struct Clean { Clean() { keys::reset(); } ~Clean() { keys::reset(); } };
}

TEST_CASE("keys can be changed, swapped, remembered and put back") {
    Clean c;
    CHECK(!keys::changed());
    CHECK(keys::save().empty());
    CHECK(keys::usual("KeyE") == "KeyE");
    CHECK(keys::usual("ShiftRight") == "ShiftLeft");
    CHECK(keys::usual("Tab") == "Tab");
    CHECK(keys::usual("Digit3") == "Digit3");

    keys::bind(of("E"), "KeyK");                             // a free key: the old one does nothing now
    CHECK(keys::usual("KeyK") == "KeyE");
    CHECK(keys::usual("KeyE").empty());
    CHECK(keys::word("{E}  pick up   |   Hold {G}") == "K  pick up   |   Hold G");
    keys::bind(of("F"), "KeyW");                             // a used one: they swap
    CHECK(keys::usual("KeyW") == "KeyF");
    CHECK(keys::usual("KeyF") == "KeyW");
    CHECK(keys::walking().starts_with("KeyF "));
    CHECK(keys::changed());

    const std::string kept = keys::save();
    keys::reset();
    CHECK(keys::usual("KeyW") == "KeyW");
    keys::load(kept);
    CHECK(keys::usual("KeyK") == "KeyE");
    CHECK(keys::usual("KeyW") == "KeyF");
    CHECK(keys::save() == kept);
    std::set<std::string> all;
    for (size_t i = 0; i < keys::actions().size(); ++i) all.insert(keys::bound(static_cast<int>(i)));
    CHECK(all.size() == keys::actions().size());

    for (const char* no : {"Tab", "Escape", "Digit1", "Digit6", "F5", "AltLeft", "MetaLeft"}) { keys::bind(of("E"), no); CHECK(keys::usual("KeyK") == "KeyE"); }
    keys::load("KeyE KeyW\nnonsense KeyU\nKeyT Tab\n");       // two on one key, and rubbish: the usual keys
    CHECK(!keys::changed());
    for (const auto& a : keys::actions()) CHECK(keys::word("{" + std::string(a.token) + "}") == a.token);
}
