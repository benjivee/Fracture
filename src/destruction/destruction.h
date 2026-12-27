#pragma once
// Decides what breaks. Buildings are parts held together by joints. While a part has a path to the ground it
// stands still and the load solver watches its joints. Once cut off, it falls as a real body, together with
// whatever is still attached to it.
#include "physics/physics.h"
#include "structure/frame.h"
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <deque>
#include <functional>
#include <map>
#include <random>
#include <string>

namespace fr {

// How strongly two parts hold on to each other. Pressures in MPa.
struct Grip {
    float pull, push, cut, bend;
    float parting;               // joules per square metre to knock it apart
    float stiff = 1;             // share of the material's own stiffness
    bool ductile = false;        // tears slowly: keeps hanging on after it gives way
};
namespace grip {
constexpr Grip Cast{1.6f, 30, 3, 2.5f, 12000};                          // concrete to concrete, with steel bars inside
constexpr Grip Bolted{25, 200, 10, 2.5f, 90000, 0.5f, true};           // steel beam to column
constexpr Grip Seat{0.015f, 30, 0.6f, 0.1f, 2500, 0.6f};              // floor resting on a beam
constexpr Grip Studs{0.40f, 30, 1.0f, 1.0f, 4000, 0.5f};             // concrete floor poured onto a steel beam, with studs in it
constexpr Grip Cleats{0.40f, 30, 1.0f, 1.0f, 4000, 0.03f};            // the same for half a floor beside stairs: it gives as the frame settles
constexpr Grip Seam{0.08f, 30, 0.20f, 0.25f, 800, 0.01f};             // two floor slabs side by side, with filler between them
constexpr Grip Mortar{0.35f, 10, 0.5f, 0.7f, 900, 0.5f};             // brick to brick
constexpr Grip Tie{0.25f, 10, 0.4f, 0.5f, 700, 0.004f};              // wall to frame: steadies it, carries little
constexpr Grip Nailed{1.6f, 12, 1.8f, 6, 2600, 0.6f};                // timber to timber, or timber to a wall
constexpr Grip Screwed{1.2f, 20, 1.2f, 2.0f, 350, 0.02f};            // sheet metal on its frame
constexpr Grip Hung{3, 20, 3, 6, 350, 0.002f};             // the outer skin of a tower on its frame: it carries only itself
constexpr Grip Putty{0.4f, 10, 0.4f, 0.6f, 150, 0.007f};              // glass in its frame
}

Grip gripFor(const ObjectDesc& a, const ObjectDesc& b, int above);   // the usual way to fix two such parts; above: 1 = a lies on b, -1 = b on a, 0 = side by side

struct Puff { glm::vec3 at, speed; float size; int count; MaterialId mat; bool blast = false; };   // dust and crumbs, for drawing

// Something that can be heard. size: cubic metres for a break, joules for a knock and for steel that bends.
struct Noise { enum Kind { Break, Knock, Bend } kind; glm::vec3 at; MaterialId mat; float size; };

class Destruction {
public:
    static constexpr int kSolveWork = 2500;             // block sums a step, about 2 ms on a slow machine
    static constexpr float kLarger = 45;                // how much larger than life a building in trouble leans and sags
    static constexpr float kWave = 190;                 // metres a second: a little slower than sound, so one can see it run
    static constexpr float kBoomReach = 150; // metres from its path within which a sonic boom can break windows
    // Something flew this way faster than sound. Its shock wave follows at an angle: it bursts windows, most of them close by, and knocks light things about.
    void boom(glm::vec3 from, glm::vec3 to, float mach, ObjectId self);
    int boomed() const { return boomed_; }              // panes that sonic booms have broken so far
    int maxDebris = 350;                                // loose pieces kept, a graphics setting
    explicit Destruction(Physics& p) : physics_(p) {}
    const Physics& physics() const { return physics_; }
    ~Destruction() { clear(); }

    // Building
    void clear();                                       // forgets everything; call before Physics::clear()
    int site(std::string name, glm::vec3 centre, bool small = false);   // starts a new building. Every building balances its own loads
    ObjectId part(ObjectDesc d, bool anchored = false, bool rooted = false);        // anchored: a foundation, which nothing breaks. rooted: it stands in the ground too, but it breaks
    bool join(ObjectId a, ObjectId b, const Grip& g, float reach = 0.03f);   // where two boxes touch
    int joinTouching(ObjectId id, bool sameSite = false, const Grip* steel = nullptr);     // steel: how to fix it to steel parts, when not in the usual way
      // fixes a part to every standing part it touches; returns how many
    void settle();                                      // lets go of what stands on nothing, such as cars, and balances the loads without breaking anything
    // Adds a part during play. It must touch something that stands, or the ground.
    ObjectId build(const ObjectDesc& d, bool onGround);
    bool fits(const ObjectDesc& d) const;               // no standing part is in the way
    bool touches(const ObjectDesc& d) const;
    // Restores one missing or damaged thing of a building, nearest first. False when nothing is left to do.
    bool repair(int site, glm::vec3 at, float reach);
    void belongs(int site, int host) { sites_[size_t(site)].host = host; }
    void rebuild(int site) { for (int i = 0; i < 4000 && repair(site, sites_[size_t(site)].centre, 1000); ++i) {} }
    int missing(int site) const;                        // parts that are not as they were built
    std::vector<int> missing() const;                   // the same for every building at once
    void planned(const std::function<void(int site, const ObjectDesc&)>& see) const { for (const PlanPart& k : plans_) if (k.site >= 0) see(k.site, k.desc); }     // every part as it was built
    int siteOf(ObjectId id) const;                      // also finds the building a fallen piece came from
    int siteNear(glm::vec3 at, float reach) const;

    // Damage. Energies are in joules, `dir` is the direction of the blow.
    bool hit(ObjectId id, glm::vec3 at, glm::vec3 dir, float energy, float push = 0);
    void explode(glm::vec3 at, float kilograms, bool fuel = false, float dig = 1);      // dig: how much harder than its weight it hits the ground
    // A shock wave reaching many things in the same step: each takes its own energy, or is burnt away on the spot.
    struct Blow { ObjectId id; float energy, push; bool gone; };
    void blow(const std::vector<Blow>& all, glm::vec3 from);
    static constexpr float kNuclear = 500;              // anything that goes off with this much is left to the disasters: takeNuclear()
    std::vector<glm::vec3> takeNuclear() { return std::exchange(nuclear_, {}); }
    bool cut(ObjectId id, glm::vec3 at);                // steel: severs the nearest joint; the rest: cuts through
    bool pull(ObjectId id, glm::vec3 dir, float newtons);  // drags at a standing part; true when it comes off
    void burnUp(ObjectId id);                           // fire has eaten it
    void remove(ObjectId id);                           // takes one object away, building part or not

    void brace(ObjectId id, float times);               // makes everything it is joined to hold on harder, for vehicles
    void adopt(ObjectId id);                            // everything it is joined to stops being part of a plan: no repairs

    void reseed(uint32_t s) { rng_.seed(s); }           // other dice: the same blow breaks things a little differently
    void letGo(int site);                               // cuts it from the ground: whatever still holds together goes down as one
    int siteCount() const { return static_cast<int>(sites_.size()); }
    // Takes the ground from under small footings, such as those of lamps and trees: `deep` says how far it sank at a place.
    void undermine(const std::function<float(glm::vec2)>& deep, const std::function<float(glm::vec2)>& surface, glm::vec2 middle, float reach);
    void raze(int site, float share);                   // takes the top off a building and leaves this share of its height
    void erase(ObjectId id);                            // the same, and repairs will not bring it back

    // Pushes a whole building sideways, in shares of its weight, as an earthquake or a storm does. Taken over once the solver is done with the last push.
    void sway(int site, glm::vec2 share);
    void still();                                       // all buildings: no more swaying

    void step();                                        // after Physics::step()

    std::vector<Puff> takePuffs() { return std::exchange(puffs_, {}); }
    std::vector<Noise> takeNoises() { return std::exchange(noises_, {}); }
    struct Blast { glm::vec3 at; float kg; bool fuel; float dig = 1; };
    std::vector<Blast> takeBlasts() { return std::exchange(blastsDone_, {}); }
    float wear(ObjectId id) const;                      // 0 = new, 1 = about to break
    float wear(const Object& o) const;
    int standing() const { return standing_; }
    struct Site {
        std::string name;
        glm::vec3 centre{0};
        glm::vec2 lo{1e9f}, hi{-1e9f};                  // footprint, for the map
        bool small = false;                             // street furniture and cars: not a building to list or to mark on the map
        int host = -1;                                  // furniture: the building it stands in
        size_t first = ~size_t(0);                      // no part of it has a lower number
        int planned = 0, standing = 0;                  // parts as built, and parts holding now
        float worst = 0;                                // load of the hardest working part
        glm::vec2 sway{0};                              // sideways push, in shares of the weight
        int hold = 0;                                   // steps during which repair props keep it from giving way
        int groan = 0;                                  // steps until what is overloaded gives way: first it bends, and one can see and hear it
        bool warned = false;                            // it has groaned: nothing waits any more until it holds again
        int failing = 0;                                // and until this step, however well it seems to hold
        struct Doomed { int joint; ObjectId a, b; };    // a joint between two objects, or -1 and an object
        std::vector<Doomed> doomed;                     // what lets go when the groaning is over
        float high = 0;                                 // of its tallest part
        bool leaning = false;                           // some of its parts are still on their way to where the load pushes them
        bool changed = false, balanced = true;
        Frame frame;
        std::vector<int> frameParts, frameJoints;
    };
    const std::vector<Site>& sites() const { return sites_; }
    float load(ObjectId id) const { const int p = partOf(id); return p >= 0 ? parts_[size_t(p)].use : 0; }   // share of its strength in use
    int links(ObjectId id) const { const int p = partOf(id); return p >= 0 ? static_cast<int>(parts_[size_t(p)].joints.size()) : 0; }
    int joined() const;
    float worstLoad() const;                            // of all buildings; 1 = a joint is about to fail
    glm::dvec3 groundReaction() const;
    double standingWeight() const;
    bool busy() const;
    bool isStanding(ObjectId id) const { const int p = partOf(id); return p >= 0 && parts_[size_t(p)].standing; }
    bool foundation(ObjectId id) const { const int p = partOf(id); return p >= 0 && parts_[size_t(p)].anchored && !parts_[size_t(p)].rooted; }        // nothing breaks it
    float energyScale = 1;                              // player setting: how easily things break

private:
    void uproot(int part);                              // it no longer stands in the ground
    struct Part {
        ObjectId object = kNoObject;
        bool anchored = false, standing = true, rooted = false;
        std::vector<int> joints;
        float extra = 0;                                // weight of rubble lying on it, newtons
        float use = 0;
        int site = 0, plan = -1;                        // the building, and the original part it is or was cut from
        // How far the load has pushed it, drawn larger than life: see lean().
        Transform rest;                                 // where it stands without that
        glm::vec3 shift{0}, turn{0}, shiftTo{0}, turnTo{0}, shift0{0}, turn0{0};     // now, where it is going, and what counts as nothing: how the whole building settled
        bool known = false, leans = false;              // the last two are set; it is not at rest
    };
    struct Joint {
        int a = -1, b = -1;
        glm::vec3 at{0}, n{0, 1, 0}, u{1, 0, 0};        // in the frame of part a
        float w = 1, h = 1;                             // size along u, and across it
        Grip g{};
        float modulus = 30;
        bool alive = false;
        int plan = -1;
    };
    struct PlanPart { ObjectDesc desc; bool anchored, rooted; int site; ObjectId live; std::vector<int> joints; };   // how it was built
    struct PlanJoint { int a, b; Grip g; float reach; int live; };
    struct Hinge {
        ObjectId a, b;
        glm::vec3 atA, atB;                             // in each object's own frame
        float limit;                                    // newtons
        JPH::Ref<JPH::PointConstraint> joint;
        int age = 0;
    };
    struct Piece {
        ObjectDesc desc;
        std::vector<std::pair<int, std::vector<glm::vec3>>> touching;  // other piece, shared face in world space
        ObjectId id = kNoObject;
        int part = -1;
    };

    int partOf(ObjectId id) const { return id < partOf_.size() ? partOf_[id] : -1; }
    int newPart(ObjectId id, bool standing, int site, int plan);
    void touch(int part) { sites_[size_t(parts_[size_t(part)].site)].changed = true; }
    bool whole(int plan) const;
    void clearSpace(const ObjectDesc& d);
    void clearLeftovers(int site);
    void merge(int into, int from);
    void dropPart(int p);
    int newJoint(Joint j);
    void breakJoint(int j, bool overload);
    float capacity(const Object& o) const;
    float take(ObjectId id, float energy, glm::vec3 at, glm::vec3 dir, float push);   // returns the energy used up
    void shock(ObjectId id, glm::vec3 at, float energy);
    void shatter(ObjectId id, glm::vec3 at, float radius, glm::vec3 dir, float push);
    std::vector<Piece> cutUp(const Object& o, uint32_t seed) const;
    void bend(ObjectId id, float energy, glm::vec3 dir);
    void sag(ObjectId id, float angle);
    void regroup(const std::vector<Physics::Group>& groups);
    std::vector<std::vector<ObjectId>> connected(const std::vector<ObjectId>& ids) const;
    void impacts();
    void freed(ObjectId id);
    void release();                                     // lets go of everything that lost its path to the ground
    void splitBodies();
    void rubble();
    void loads();
    bool judge(Site& s, bool breakThings);
    void giveWay(Site& s);                              // breaks what is doomed
    void buildFrame(Site& s, int index);
    void hinges();
    void lean(Site& s);                                 // after a solve: where its parts go
    void leaning();                                     // moves them there
    void straighten(int site);
    void snap();                                        // tall pieces break in two while they fall
    void waves();                                       // blast waves on their way out
    const Transform& place(const Part& k) const { return k.leans ? k.rest : physics_.objects()[k.object].curr; }
    void tidy();
    void topple();                                      // big pieces that landed upright do not stay up
    void blasts();
    float jointUse(const Joint& j, const FrameJoint& f) const;
    void noise(Noise::Kind k, glm::vec3 at, MaterialId m, float size) { if (noises_.size() < 160) noises_.push_back({k, at, m, size}); }
    void puff(glm::vec3 at, glm::vec3 speed, float size, int count, MaterialId m) { if (puffs_.size() < 400) puffs_.push_back({at, speed, size, count, m}); }
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }

    Physics& physics_;
    std::vector<Part> parts_;
    std::vector<int> freeParts_, freeJoints_;
    std::vector<Joint> joints_;
    std::vector<int> partOf_;
    std::vector<ObjectId> torn_;                        // one member of each loose body that lost a joint
    std::vector<Hinge> hinges_;
    std::deque<ObjectId> debris_;
    std::vector<std::pair<JPH::BodyID, std::vector<ObjectId>>> resting_;
    std::vector<Site> sites_{1};
    std::vector<PlanPart> plans_;
    std::vector<PlanJoint> planJoints_;
    std::vector<std::pair<int, ObjectId>> fuses_;       // drums about to go off, and the steps left
    size_t turn_ = 0;
    std::map<uint32_t, int> upright_;                   // big loose pieces at rest, and for how many looks
    std::vector<Puff> puffs_;
    std::vector<Noise> noises_;
    std::vector<Blast> blastsDone_;
    struct Shock { int due; ObjectId id; float push; glm::vec3 way; };       // a pane or a loose thing that a sonic boom is about to reach
    std::vector<Shock> shocks_;
    void shocks();
    struct Front { glm::vec3 at; float size, r; std::vector<std::pair<float, ObjectId>> met; size_t next; };      // met: panes and loose things, nearest first
    std::vector<Front> fronts_;
    int boomed_ = 0;
    std::vector<glm::vec3> nuclear_;
    std::mt19937 rng_{7};
    bool dirty_ = false;
    std::vector<ObjectId> squashed_;                         // rubber that is still springing back
    int standing_ = 0, tick_ = 0;
    float gravity_ = 9.81f;
};
} // namespace fr
