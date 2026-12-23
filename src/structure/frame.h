#pragma once
// Works out how load travels through a structure. Parts are stiff blocks, joints are springs that resist
// pulling, pushing, sliding and bending. No physics engine here, only the equations of balance.
#include <array>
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
    std::vector<Move> moves;                     // the answer: how far each part gives

    void prepare();                              // after changing nodes or joints
    bool solve(int maxWork = 1 << 30);           // true once balanced; false = call again to continue
    void readForces();
    glm::dvec3 groundReaction() const;           // total push of the ground on the structure
    const std::vector<int>& links(size_t node) const { return links_[node]; }   // joints of a part

private:
    using Block = std::array<double, 36>;
    struct Near { int node, block; };
    struct Column { int node; Block inverse; std::vector<std::pair<int, Block>> others; };
    std::vector<Block> blocks_, diagonal_;
    std::vector<std::array<double, 6>> right_;
    std::vector<std::vector<Near>> near_;
    std::vector<std::vector<int>> links_;
    std::vector<int> slot_, left_;
    std::vector<Column> columns_;
    int work_ = 0;
    bool done_ = false;
};
} // namespace fr
