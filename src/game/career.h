#pragma once
// Challenges and awards: what they ask, and what the player has done so far.
// Only rules and numbers. work.h runs a challenge in the world, board.cpp shows it all.
#include "tools/breaker.h"
#include <array>
#include <set>
#include <string>
#include <vector>

namespace fr {
constexpr unsigned bit(Tool t) { return 1u << static_cast<int>(t); }

enum class Goal {
    Restore,     // put a damaged building back together
    Count,       // knock out as many building parts as possible, anywhere
    Throw        // throw something heavy as far as possible
};
struct Extra {                                   // what the second and the third star ask
    enum Kind { Time, Score } kind;
    int value;                                   // seconds or points
};
struct Challenge {
    const char *id, *name, *brief;
    Goal goal;
    const char* site;                            // the building to restore, or null
    int target;                                  // percent, parts or metres
    unsigned tools;                              // what may be used
    int charges, seconds;                        // how many, and how long. 0 seconds: no limit
    Extra second, third;
    glm::vec3 from;                              // where the player starts
};
const std::vector<Challenge>& challenges();
std::string describe(const Extra& e, const Challenge& c);
std::string goalText(const Challenge& c);

// How strong the tools are from the start.
struct Power { static constexpr float hammer = 2.5f, charge = 4.5f, cutter = 2, mender = 2, gun = 1.6f; };

struct Award { const char *id, *name, *text; };
const std::vector<Award>& awards();

class Career {
public:
    struct Result { int stars = 0; bool better = false; };
    int stars() const;                           // the best of every challenge added up
    int best(const std::string& challenge) const;
    int score(const std::string& challenge) const;     // best result of a challenge
    Result finish(const Challenge& c, int stars, int score = 0);
    bool grant(const std::string& award);        // true the first time
    bool has(const std::string& award) const { return awards_.count(award) > 0; }
    std::set<int> found;                         // golden gears, by number
    std::set<std::string> felled;                // buildings brought down at any time

    std::string write() const;                   // one line per fact, so that later versions can still read it
    void read(const std::string& text);

private:
    struct Best { int stars = 0, score = 0; };
    std::vector<std::pair<std::string, Best>> best_;
    std::set<std::string> awards_;
};
} // namespace fr
