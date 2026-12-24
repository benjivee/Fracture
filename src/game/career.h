#pragma once
// Jobs, challenges, research and awards: what they ask, what they pay, and what the player has done so far.
// Only rules and numbers. work.h runs a job in the world, board.cpp shows it all.
#include "tools/breaker.h"
#include <array>
#include <set>
#include <string>
#include <vector>

namespace fr {
constexpr unsigned bit(Tool t) { return 1u << static_cast<int>(t); }

enum class Goal {
    Wreck,       // bring down `target` percent of a building
    Restore,     // put a damaged building back together
    Count,       // knock out as many building parts as possible, anywhere
    Throw        // throw something heavy as far as possible
};
struct Extra {                                   // what the second and the third star ask
    enum Kind { Time, Charges, More, Keep, Score } kind;
    int value;                                   // seconds, charges, percent, percent, points
};
struct Job {
    const char *id, *name, *brief;
    bool challenge;
    Goal goal;
    const char* site;                            // the building, or the start of several names
    int target;                                  // percent, parts or metres
    const char* keep;                            // a building that must survive, or null
    int keepShare;                               // percent of it that must stay whole
    unsigned tools;                              // what may be used
    int charges, seconds;                        // how many, and how long. 0 seconds: no limit
    Extra second, third;
    int pay, stars;                              // money for the first time, and stars needed to be offered it
    glm::vec3 from;                              // where the player starts
};
const std::vector<Job>& jobs();
std::string describe(const Extra& e, const Job& j);
std::string goalText(const Job& j);

// What research improves. Hammer and charge sizes count in jobs, where the free sliders are locked. The rest works everywhere.
struct Kit {
    float hammer = 1, charge = 2, cutter = 1, mender = 1, gun = 1;
    int extraCharges = 0;
    bool fuse = false;
};
struct Study { const char *id, *name, *text; int cost; const char* after; };   // after: must be known first, or null
const std::vector<Study>& studies();

struct Award { const char *id, *name, *text; int pay; };
const std::vector<Award>& awards();

class Career {
public:
    struct Result { int stars = 0, pay = 0; bool better = false; };
    int money = 0;
    int stars() const;                           // the best of every job added up
    int best(const std::string& job) const;
    int score(const std::string& job) const;     // best result of a challenge
    bool open(const Job& j) const { return stars() >= j.stars; }
    Result finish(const Job& j, int stars, int score = 0);   // pays in full once, a quarter after that
    bool canStudy(const Study& s) const;
    bool study(const std::string& id);           // false when it is too dear, not open yet or already known
    bool knows(const std::string& id) const { return known_.count(id) > 0; }
    bool grant(const std::string& award);        // true the first time
    bool has(const std::string& award) const { return awards_.count(award) > 0; }
    Kit kit() const;
    const char* rank() const;
    std::set<int> found;                         // golden gears, by number
    std::set<std::string> felled;                // buildings brought down at any time

    std::string write() const;                   // one line per fact, so that later versions can still read it
    void read(const std::string& text);

private:
    struct Best { int stars = 0, score = 0; };
    std::vector<std::pair<std::string, Best>> best_;
    std::set<std::string> known_, awards_;
};
} // namespace fr
