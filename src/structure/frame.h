#pragma once
// Works out how load travels through a structure. Parts are stiff blocks, joints are springs that resist
// pulling, pushing, sliding and bending. No physics engine here, only the equations of balance.
#include <glm/glm.hpp>
#include <vector>

namespace fr {

struct FrameNode {
    glm::dvec3 pos{0};
    glm::dvec3 load{0};                          // newtons, applied at pos
    bool fixed = false;                          // part of the ground
};
struct FrameJoint {
    int a = 0, b = 0;                            // node numbers; the normal points from a to b
    glm::dvec3 at{0};
    glm::dvec3 n{0, 1, 0}, u{1, 0, 0}, v{0, 0, 1};
    double pull = 1, slide = 1, twist = 1, bendU = 1, bendV = 1;   // stiffness, N/m and N m/rad
    // Results, acting on b: x along the normal (positive = pulled apart), y along u, z along v.
    glm::dvec3 force{0}, moment{0};
};
struct Move { glm::dvec3 shift{0}, turn{0}; };

class Frame {
public:
    std::vector<FrameNode> nodes;
    std::vector<FrameJoint> joints;
    std::vector<Move> moves;                     // how far each part gives; keep it to start the next solve close

    void prepare();                              // after changing nodes or joints
    bool solve(int maxRounds, double tolerance = 1e-4);  // true once balanced; call again to continue
    void readForces();
    glm::dvec3 groundReaction() const;           // total push of the ground on the structure
    int rounds() const { return rounds_; }

private:
    struct Six { double v[6]; };
    void apply(const std::vector<Six>& x, std::vector<Six>& y) const;
    std::vector<Six> inverse_, r_, p_, z_, ap_;  // inverse_ holds one 6x6 block per node, row by row
    double rz_ = 0, target_ = 0;
    int rounds_ = 0;
    bool started_ = false;
};
} // namespace fr
