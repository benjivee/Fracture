#include "game/career.h"
#include <algorithm>
#include <sstream>

namespace fr {
namespace {
constexpr unsigned kLook = bit(Tool::Hands) | bit(Tool::Scanner), kHammer = kLook | bit(Tool::Hammer), kCharges = kLook | bit(Tool::Charges), kGun = kLook | bit(Tool::Gravity),
                   kMend = kLook | bit(Tool::Repair), kAll = kHammer | kCharges | kGun | bit(Tool::Cutter);
using X = Extra;
} // namespace

const std::vector<Challenge>& challenges() {
    static const std::vector<Challenge> list{
        {"sixty", "Sixty seconds", "Hammer, cutter, gravity gun and twelve charges. Knock out as many building parts as you can. The clock starts with your first move.", Goal::Count, nullptr, 100, kAll, 12, 60, {X::Score, 400}, {X::Score, 800}, {128, 0.1f, 32}},
        {"single", "Just the one", "A single charge, anywhere you like. How much can it bring down?", Goal::Count, nullptr, 40, kCharges, 1, 0, {X::Score, 120}, {X::Score, 200}, {128, 0.1f, 32}},
        {"arms", "Strong arms", "Only the hammer, for sixty seconds.", Goal::Count, nullptr, 15, kHammer, 0, 60, {X::Score, 40}, {X::Score, 75}, {188, 0.2f, -31}},
        {"throw", "Car toss", "Pick up a parked car with the gravity gun, aim up and let it fly. It is measured where it lands.", Goal::Throw, nullptr, 10, kGun, 0, 60, {X::Score, 18}, {X::Score, 28}, {198, 0.1f, 32}},
        {"rebuild", "Master builder", "The top of the factory is gone. Put it back against the clock.", Goal::Restore, "Factory", 100, kMend, 0, 75, {X::Time, 40}, {X::Time, 25}, {45, 0.1f, 19}},
    };
    return list;
}

std::string describe(const Extra& e, const Challenge& c) {
    const std::string n = std::to_string(e.value);
    return e.kind == X::Time ? "Finish within " + n + " seconds" : c.goal == Goal::Throw ? "Throw it " + n + " m" : "Knock out " + n + " parts";
}
std::string goalText(const Challenge& c) {
    const std::string n = std::to_string(c.target);
    return c.goal == Goal::Restore ? std::string("Repair the ") + c.site : c.goal == Goal::Throw ? "Throw a car " + n + " m" : "Knock out " + n + " parts";
}

const std::vector<Award>& awards() {
    static const std::vector<Award> list{
        {"down1", "Ground level", "Bring down a building"},
        {"down5", "On a roll", "Bring down 5 different buildings"},
        {"down15", "City planner", "Bring down 15 different buildings"},
        {"tower", "Tall story", "Bring down the Skyline tower or the Harbour tower"},
        {"clean", "Domino day", "Knock out 200 parts within 10 seconds"},
        {"boom", "No smoking", "Set off a petrol pump"},
        {"car", "Parking trouble", "Wreck a parked car"},
        {"ball", "Heavy metal", "Damage the gatehouse with the wrecking ball"},
        {"lift", "Light as a feather", "Hold a car with the gravity gun"},
        {"view", "What a view", "Climb the footbridge"},
        {"whole", "Good as new", "Repair a badly damaged building completely"},
        {"build", "Architect", "Build 10 pieces with the builder"},
        {"perfect", "Three stars", "Finish a challenge with three stars"},
        {"swim", "Man overboard", "Go for a swim in the harbour"},
        {"ship", "That sinking feeling", "Sink the freighter"},
        {"gears", "Gear head", "Find all 15 golden gears"},
        {"all", "Nothing left to prove", "Three stars on every challenge"},
    };
    return list;
}

int Career::stars() const { int n = 0; for (auto& [id, b] : best_) n += b.stars; return n; }
int Career::best(const std::string& challenge) const { for (auto& [id, b] : best_) if (id == challenge) return b.stars; return 0; }
int Career::score(const std::string& challenge) const { for (auto& [id, b] : best_) if (id == challenge) return b.score; return 0; }

Career::Result Career::finish(const Challenge& c, int stars, int score) {
    Result r;
    r.stars = std::clamp(stars, 0, 3);
    auto it = std::find_if(best_.begin(), best_.end(), [&](auto& b) { return b.first == c.id; });
    if (it == best_.end()) { best_.push_back({c.id, {}}); it = best_.end() - 1; }
    Best& b = it->second;
    r.better = r.stars > b.stars || score > b.score;
    b.stars = std::max(b.stars, r.stars);
    b.score = std::max(b.score, score);
    return r;
}
bool Career::grant(const std::string& id) {
    for (const Award& a : awards()) if (id == a.id && awards_.insert(id).second) return true;
    return false;
}
std::string Career::write() const {
    std::ostringstream f;
    for (auto& [id, b] : best_) f << "challenge " << id << " " << b.stars << " " << b.score << "\n";
    for (auto& id : awards_) f << "award " << id << "\n";
    for (int n : found) f << "gear " << n << "\n";
    for (auto& name : felled) f << "felled " << name << "\n";
    return f.str();
}
void Career::read(const std::string& text) {
    *this = Career{};
    std::istringstream f(text);
    for (std::string line; std::getline(f, line);) {
        std::istringstream l(line);
        std::string what, id;
        l >> what;
        if (what == "gear") { if (int n = -1; l >> n && n >= 0 && n < 64) found.insert(n); }
        else if (what == "challenge" || what == "job") {       // "job": saved before 0.19
            Best b;
            if (!(l >> id >> b.stars >> b.score) || std::none_of(challenges().begin(), challenges().end(), [&](auto& j) { return id == j.id; })) continue;
            b.stars = std::clamp(b.stars, 0, 3);
            std::erase_if(best_, [&](auto& x) { return x.first == id; });
            best_.push_back({id, b});
        } else if (what == "award" && l >> id && std::any_of(awards().begin(), awards().end(), [&](auto& a) { return id == a.id; })) awards_.insert(id);
        else if (what == "felled" && std::getline(l >> std::ws, id) && !id.empty()) felled.insert(id);
    }
}
} // namespace fr
