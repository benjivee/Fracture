#pragma once
// Decides what breaks. Buildings are parts held together by joints. While a part has a path to the ground it
// stands still and the load solver watches its joints. Once cut off, it falls as a real body, together with
// whatever is still attached to it.
#include "physics/physics.h"
#include "structure/frame.h"
#include <Jolt/Physics/Constraints/PointConstraint.h>
#include <deque>
#include <random>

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
constexpr Grip Mortar{0.35f, 10, 0.5f, 0.7f, 900, 0.5f};             // brick to brick
constexpr Grip Tie{0.25f, 10, 0.4f, 0.5f, 700, 0.004f};              // wall to frame: steadies it, carries little
constexpr Grip Putty{0.4f, 10, 0.4f, 0.6f, 150, 0.01f};              // glass in its frame
}

struct Puff { glm::vec3 at, speed; float size; int count; MaterialId mat; bool blast = false; };   // dust and crumbs, for drawing

class Destruction {
public:
    static constexpr int kSolveWork = 2500;             // block sums a step, about 2 ms on a slow machine
    int maxDebris = 350;                                // loose pieces kept, a graphics setting
    explicit Destruction(Physics& p) : physics_(p) {}
    ~Destruction() { clear(); }

    // Building
    void clear();                                       // forgets everything; call before Physics::clear()
    ObjectId part(ObjectDesc d, bool anchored = false);
    bool join(ObjectId a, ObjectId b, const Grip& g, float reach = 0.03f);   // where two boxes touch
    void settle();                                      // balances the loads without breaking anything

    // Damage. Energies are in joules, `dir` is the direction of the blow.
    bool hit(ObjectId id, glm::vec3 at, glm::vec3 dir, float energy, float push = 0);
    void explode(glm::vec3 at, float kilograms);
    bool cut(ObjectId id, glm::vec3 at);                // steel: severs the nearest joint; the rest: cuts through
    void remove(ObjectId id);                           // takes one object away, building part or not

    void step();                                        // after Physics::step()

    std::vector<Puff> takePuffs() { return std::exchange(puffs_, {}); }
    float wear(ObjectId id) const;                      // 0 = new, 1 = about to break
    int standing() const { return standing_; }
    int joined() const;
    float worstLoad() const { return worst_; }          // 1 = a joint is about to fail
    glm::dvec3 groundReaction() const { return frame_.groundReaction(); }
    double standingWeight() const;
    bool busy() const { return !balanced_ || changed_; }
    bool isStanding(ObjectId id) const { const int p = partOf(id); return p >= 0 && parts_[size_t(p)].standing; }
    float energyScale = 1;                              // player setting: how easily things break

private:
    struct Part {
        ObjectId object = kNoObject;
        bool anchored = false, standing = true;
        std::vector<int> joints;
        float extra = 0;                                // weight of rubble lying on it, newtons
    };
    struct Joint {
        int a = -1, b = -1;
        glm::vec3 at{0}, n{0, 1, 0}, u{1, 0, 0};        // in the frame of part a
        float w = 1, h = 1;                             // size along u, and across it
        Grip g{};
        float modulus = 30;
        bool alive = false;
    };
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
    int newPart(ObjectId id, bool standing);
    void dropPart(int p);
    int newJoint(Joint j);
    void breakJoint(int j, bool overload);
    float capacity(const Object& o) const;
    float take(ObjectId id, float energy, glm::vec3 at, glm::vec3 dir, float push);   // returns the energy used up
    void shock(ObjectId id, glm::vec3 at, float energy);
    void shatter(ObjectId id, glm::vec3 at, float radius, glm::vec3 dir, float push);
    std::vector<Piece> cutUp(const Object& o, uint32_t seed) const;
    void bend(ObjectId id, float energy, glm::vec3 dir);
    void regroup(const std::vector<Physics::Group>& groups);
    std::vector<std::vector<ObjectId>> connected(const std::vector<ObjectId>& ids) const;
    void impacts();
    void freed(ObjectId id);
    void release();                                     // lets go of everything that lost its path to the ground
    void splitBodies();
    void rubble();
    void loads();
    bool judge(bool breakThings);
    void buildFrame();
    void hinges();
    void tidy();
    float jointUse(const Joint& j, const FrameJoint& f) const;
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
    Frame frame_;
    std::vector<int> frameParts_, frameJoints_;
    std::vector<Puff> puffs_;
    std::mt19937 rng_{7};
    bool changed_ = false, dirty_ = false, balanced_ = true;
    int standing_ = 0, tick_ = 0;
    float worst_ = 0, gravity_ = 9.81f;
};
} // namespace fr
