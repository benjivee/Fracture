#include "game/career.h"
#include <algorithm>
#include <sstream>

namespace fr {
namespace {
constexpr unsigned kLook = bit(Tool::Hands) | bit(Tool::Scanner);
constexpr unsigned kHammer = kLook | bit(Tool::Hammer), kCharges = kLook | bit(Tool::Charges), kCutter = kLook | bit(Tool::Cutter), kGun = kLook | bit(Tool::Gravity),
                   kMend = kLook | bit(Tool::Repair), kAll = kLook | bit(Tool::Hammer) | bit(Tool::Charges) | bit(Tool::Cutter) | bit(Tool::Gravity);
using X = Extra;
} // namespace

const std::vector<Job>& jobs() {
    static const std::vector<Job> list{
        {"first", "First day", "The old gatehouse has to go. Walk up to it and swing. Start with the corners.", false, Goal::Wreck, "Old gatehouse", 50, nullptr, 0, kHammer, 0, 0, {X::Time, 60}, {X::More, 80}, 300, 0, {58, 0.1f, 45}},
        {"swing", "Let it swing", "Same gatehouse, no tools. Use the green button at the wrecking crane, more than once if you need to.", false, Goal::Wreck, "Old gatehouse", 15, nullptr, 0, kLook, 0, 0, {X::Time, 30}, {X::More, 25}, 300, 0, {55, 0.1f, 45}},
        {"warmup", "Warm-up blast", "Your first explosives. Stick them to the workshop walls, step back and press R.", false, Goal::Wreck, "Workshop", 50, nullptr, 0, kCharges, 4, 0, {X::More, 75}, {X::Charges, 3}, 400, 0, {5, 0.1f, 42}},
        {"timber", "Timber", "The chimney comes down. The workshop beside it does not.", false, Goal::Wreck, "Chimney", 60, "Workshop", 75, kCharges, 3, 0, {X::Charges, 1}, {X::Keep, 95}, 500, 2, {22, 0.1f, 46}},
        {"storm", "After the storm", "A storm took the tops off four houses. Put them back before it rains again.", false, Goal::Restore, "House", 100, nullptr, 0, kMend, 0, 180, {X::Time, 120}, {X::Time, 85}, 600, 3, {194, 0.1f, -45}},
        {"drums", "Drum roll", "The factory, and all you get is a gravity gun. There are red fuel drums everywhere.", false, Goal::Wreck, "Factory", 35, nullptr, 0, kGun, 0, 0, {X::Time, 90}, {X::More, 60}, 700, 4, {45, 0.1f, 19}},
        {"legs", "Off at the legs", "Bring the water tower down with the cutter. Think about which way it will fall.", false, Goal::Wreck, "Water tower", 50, nullptr, 0, kCutter, 0, 0, {X::Time, 45}, {X::Time, 25}, 600, 5, {46, 0.1f, -10}},
        {"pumps", "Fill her up", "One charge. One petrol station. Pick the right spot.", false, Goal::Wreck, "Petrol station", 25, nullptr, 0, kCharges, 1, 0, {X::Time, 25}, {X::More, 33}, 700, 6, {250, 0.2f, -28}},
        {"house", "House call", "Take a brick house apart by hand.", false, Goal::Wreck, "House 1", 60, nullptr, 0, kHammer, 0, 0, {X::Time, 150}, {X::More, 85}, 700, 7, {190, 0.1f, -56}},
        {"corner", "Closing down sale", "The corner shops are empty. The people in the North flats are not.", false, Goal::Wreck, "Corner shops", 60, "North flats", 85, kCharges, 5, 0, {X::Charges, 3}, {X::Keep, 98}, 900, 9, {147, 0.2f, -24}},
        {"bridge", "Bridge out", "Drop the footbridge with the cutter. Do not stand under it.", false, Goal::Wreck, "Footbridge", 35, nullptr, 0, kCutter, 0, 0, {X::Time, 60}, {X::Time, 30}, 800, 11, {170, 0.1f, 32}},
        {"rush", "Rush hour", "No explosives, just a gravity gun and streets full of parked cars. Break the walls between the mill flats on the ground floor, one next to the other.", false, Goal::Wreck, "Mill flats", 40, nullptr, 0, kGun, 0, 0, {X::Time, 150}, {X::Time, 75}, 1000, 13, {159, 0.2f, 6}},
        {"clock", "Stop the clock", "The clock tower leans over the square. Bring it down without hurting the city hall.", false, Goal::Wreck, "Clock tower", 70, "City hall", 90, kCharges, 3, 0, {X::Charges, 1}, {X::Keep, 100}, 1000, 15, {134, 0.1f, 38}},
        {"hall", "Council meeting", "The city hall, and this time the clock tower stays up.", false, Goal::Wreck, "City hall", 40, "Clock tower", 90, kCharges, 8, 0, {X::Charges, 6}, {X::More, 50}, 1200, 17, {139, 0.1f, 46}},
        {"bank", "Bank job", "A concrete bank with flats next door. Take out the columns on the side away from the flats.", false, Goal::Wreck, "Bank", 60, "Mill flats", 80, kCharges, 8, 0, {X::Charges, 5}, {X::Keep, 95}, 1500, 20, {113, 0.2f, -7}},
        {"parking", "Parking fine", "Three decks of thick concrete. Find the columns that matter.", false, Goal::Wreck, "Parking garage", 50, nullptr, 0, kCharges, 10, 0, {X::Charges, 7}, {X::More, 80}, 1600, 23, {226, 0.2f, -5}},
        {"harbour", "Harbour lights", "Ten storeys, right beside the parking garage.", false, Goal::Wreck, "Harbour tower", 70, "Parking garage", 60, kCharges, 10, 0, {X::Charges, 6}, {X::Keep, 85}, 2200, 27, {244, 0.1f, 32}},
        {"skyline", "Skyline", "The big one. Everything you have learned, in one tower.", false, Goal::Wreck, "Skyline tower", 80, nullptr, 0, kCharges, 12, 0, {X::Charges, 8}, {X::Charges, 5}, 3000, 32, {194, 0.1f, 32}},

        {"sixty", "Sixty seconds", "Hammer, cutter, gravity gun and twelve charges. Knock out as many building parts as you can. The clock starts with your first move.", true, Goal::Count, nullptr, 60, nullptr, 0, kAll, 12, 60, {X::Score, 250}, {X::Score, 500}, 500, 1, {128, 0.1f, 32}},
        {"single", "Just the one", "A single charge, anywhere you like. How much can it bring down?", true, Goal::Count, nullptr, 20, nullptr, 0, kCharges, 1, 0, {X::Score, 60}, {X::Score, 100}, 500, 2, {128, 0.1f, 32}},
        {"arms", "Strong arms", "Only the hammer, for sixty seconds.", true, Goal::Count, nullptr, 15, nullptr, 0, kHammer, 0, 60, {X::Score, 40}, {X::Score, 75}, 500, 3, {188, 0.2f, -31}},
        {"throw", "Car toss", "Pick up a parked car with the gravity gun, aim up and let it fly. It is measured where it lands.", true, Goal::Throw, nullptr, 6, nullptr, 0, kGun, 0, 60, {X::Score, 10}, {X::Score, 15}, 600, 4, {198, 0.1f, 32}},
        {"rebuild", "Master builder", "The top of the factory is gone. Put it back against the clock.", true, Goal::Restore, "Factory", 100, nullptr, 0, kMend, 0, 90, {X::Time, 50}, {X::Time, 30}, 600, 8, {45, 0.1f, 19}},
    };
    return list;
}

std::string describe(const Extra& e, const Job& j) {
    const std::string n = std::to_string(e.value);
    switch (e.kind) {
    case X::Time: return "Finish within " + n + " seconds";
    case X::Charges: return e.value == 1 ? "Use only 1 charge" : "Use at most " + n + " charges";
    case X::More: return "Destroy " + n + "%";
    case X::Keep: return std::string("Keep ") + n + "% of the " + j.keep;
    case X::Score: return j.goal == Goal::Throw ? "Throw it " + n + " m" : "Knock out " + n + " parts";
    }
    return {};
}
std::string goalText(const Job& j) {
    const std::string n = std::to_string(j.target);
    switch (j.goal) {
    case Goal::Wreck: return "Destroy " + n + "% of the " + j.site;
    case Goal::Restore: return std::string("Repair ") + (std::string(j.site) == "House" ? "all four houses" : std::string("the ") + j.site);
    case Goal::Count: return "Knock out " + n + " parts";
    case Goal::Throw: return "Throw a car " + n + " m";
    }
    return {};
}

const std::vector<Study>& studies() {
    static const std::vector<Study> list{
        {"hammer1", "Heavier hammer", "Your hammer hits 1.6 times as hard in jobs.", 500, nullptr},
        {"hammer2", "Steel-shod hammer", "2.5 times as hard in jobs.", 1500, "hammer1"},
        {"charge1", "Bigger charges", "Charges of 3 kg in place of 2 kg in jobs.", 800, nullptr},
        {"charge2", "Demolition charges", "Charges of 4.5 kg in jobs.", 2500, "charge1"},
        {"spare", "Spare charges", "Two more charges on every job that gives you any.", 1200, "charge1"},
        {"fuse", "Timed fuse", "Choose how long to wait between one charge and the next. In the menu, under Tools. Works everywhere.", 1000, nullptr},
        {"cutter", "Hot cutter", "The cutter works twice as fast. Works everywhere.", 900, nullptr},
        {"mender", "Quick repair", "The repair gun puts back twice as many parts a second. Works everywhere.", 900, nullptr},
        {"gun", "Strong gravity", "The gravity gun launches 1.6 times as hard. Works everywhere.", 1400, nullptr},
    };
    return list;
}

const std::vector<Award>& awards() {
    static const std::vector<Award> list{
        {"down1", "Ground level", "Bring down a building", 100},
        {"down5", "On a roll", "Bring down 5 different buildings", 300},
        {"down15", "City planner", "Bring down 15 different buildings", 1000},
        {"tower", "Tall story", "Bring down the Skyline tower or the Harbour tower", 500},
        {"clean", "Domino day", "Knock out 200 parts within 10 seconds", 400},
        {"boom", "No smoking", "Set off a petrol pump", 200},
        {"car", "Parking trouble", "Wreck a parked car", 200},
        {"ball", "Heavy metal", "Damage the gatehouse with the wrecking ball", 200},
        {"lift", "Light as a feather", "Hold a car with the gravity gun", 100},
        {"view", "What a view", "Climb the footbridge", 100},
        {"whole", "Good as new", "Repair a badly damaged building completely", 300},
        {"build", "Architect", "Build 10 pieces with the builder", 200},
        {"perfect", "Three stars", "Finish a job with three stars", 200},
        {"learn", "Bright idea", "Finish your first research", 100},
        {"stars30", "Professional", "Collect 30 stars", 1000},
        {"swim", "Man overboard", "Go for a swim in the harbour", 100},
        {"ship", "That sinking feeling", "Sink the freighter", 500},
        {"gears", "Gear head", "Find all 15 golden gears", 2000},
        {"all", "Nothing left to prove", "Three stars on every job and challenge", 5000},
    };
    return list;
}

int Career::stars() const { int n = 0; for (auto& [id, b] : best_) n += b.stars; return n; }
int Career::best(const std::string& job) const { for (auto& [id, b] : best_) if (id == job) return b.stars; return 0; }
int Career::score(const std::string& job) const { for (auto& [id, b] : best_) if (id == job) return b.score; return 0; }

Career::Result Career::finish(const Job& j, int stars, int score) {
    Result r;
    r.stars = std::clamp(stars, 0, 3);
    auto it = std::find_if(best_.begin(), best_.end(), [&](auto& b) { return b.first == j.id; });
    if (it == best_.end()) { best_.push_back({j.id, {}}); it = best_.end() - 1; }
    Best& b = it->second;
    r.better = r.stars > b.stars || score > b.score;
    // The first star is worth the pay, the other two half of it each. What was paid before is not paid again.
    auto worth = [&](int s) { return s ? j.pay + j.pay * (s - 1) / 2 : 0; };
    r.pay = std::max(worth(r.stars) - worth(b.stars), 0);
    if (r.stars && r.pay == 0) r.pay = j.pay / 4;
    b.stars = std::max(b.stars, r.stars);
    b.score = std::max(b.score, score);
    money += r.pay;
    return r;
}
bool Career::canStudy(const Study& s) const { return !knows(s.id) && money >= s.cost && (!s.after || knows(s.after)); }
bool Career::study(const std::string& id) {
    for (const Study& s : studies()) if (id == s.id && canStudy(s)) { money -= s.cost; known_.insert(id); return true; }
    return false;
}
bool Career::grant(const std::string& id) {
    for (const Award& a : awards()) if (id == a.id && awards_.insert(id).second) { money += a.pay; return true; }
    return false;
}
Kit Career::kit() const {
    Kit k;
    k.hammer = knows("hammer2") ? 2.5f : knows("hammer1") ? 1.6f : 1.0f;
    k.charge = knows("charge2") ? 4.5f : knows("charge1") ? 3.0f : 2.0f;
    k.extraCharges = knows("spare") ? 2 : 0;
    k.fuse = knows("fuse");
    k.cutter = knows("cutter") ? 2.0f : 1.0f;
    k.mender = knows("mender") ? 2.0f : 1.0f;
    k.gun = knows("gun") ? 1.6f : 1.0f;
    return k;
}
const char* Career::rank() const {
    const int s = stars();
    return s >= 60 ? "Legend" : s >= 45 ? "Master blaster" : s >= 30 ? "Demolition expert" : s >= 15 ? "Wrecker" : s >= 5 ? "Site worker" : "Trainee";
}

std::string Career::write() const {
    std::ostringstream f;
    f << "money " << money << "\n";
    for (auto& [id, b] : best_) f << "job " << id << " " << b.stars << " " << b.score << "\n";
    for (auto& id : known_) f << "study " << id << "\n";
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
        if (what == "money") { l >> money; money = std::max(money, 0); }
        else if (what == "gear") { if (int n = -1; l >> n && n >= 0 && n < 64) found.insert(n); }
        else if (what == "job") {
            Best b;
            if (!(l >> id >> b.stars >> b.score) || std::none_of(jobs().begin(), jobs().end(), [&](auto& j) { return id == j.id; })) continue;
            b.stars = std::clamp(b.stars, 0, 3);
            std::erase_if(best_, [&](auto& x) { return x.first == id; });
            best_.push_back({id, b});
        } else if (what == "study" && l >> id && std::any_of(studies().begin(), studies().end(), [&](auto& s) { return id == s.id; })) known_.insert(id);
        else if (what == "award" && l >> id && std::any_of(awards().begin(), awards().end(), [&](auto& a) { return id == a.id; })) awards_.insert(id);
        else if (what == "felled" && std::getline(l >> std::ws, id) && !id.empty()) felled.insert(id);
    }
}
} // namespace fr
