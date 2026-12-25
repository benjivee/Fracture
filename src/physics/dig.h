#pragma once
// Holes in the ground. Where something went off, the flat slabs and the hills are cut away in squares of 2 metres, and a finer ground takes their place:
// heights every half metre, with a hole and a low rim of what was thrown out. Pure geometry; digging.h puts it into the world.
#include "physics/physics.h"
#include <unordered_set>

namespace fr::dig {
constexpr int kMark = 1000;                                  // ObjectDesc::cell of the object that stands for one hole: ShapeKind::Land, size = radius, depth, radius
constexpr glm::vec2 kLo{-324, -500};                         // the corner of the world, and its size in metres
constexpr glm::ivec2 kSize{1060, 794};
constexpr float kFine = 0.5f, kBlock = 2, kTile = 12;        // between two heights; what is cut out of a slab; what is drawn and replaced at once
constexpr int kPoints = 25;                                  // along one side of a tile
constexpr int kTiles = 192;                                  // that can be open at once
constexpr glm::ivec2 kBlocks{kSize.x / 2, (kSize.y + 1) / 2}, kPicture{kSize.x * 2, kSize.y * 2};

struct Hole { glm::vec2 at{0}; float radius = 0, depth = 0; bool operator==(const Hole&) const = default; };
inline glm::ivec2 blockOf(glm::vec2 p) { return glm::ivec2(glm::floor((p - kLo) / kBlock)); }
inline int key(glm::ivec2 b) { return b.y * kBlocks.x + b.x; }

// The ground as it was built: how high it is, and where nothing can be dug.
class Ground {
public:
    struct Slab { glm::vec2 lo, hi; float top; ObjectId id; };
    void read(const std::vector<Object>& world);
    void keep(glm::vec2 lo, glm::vec2 hi) { kept_.push_back({lo, hi, 0, kNoObject}); }        // water, for one
    bool empty() const { return slabs_.empty(); }
    float height(glm::vec2 p) const;                         // -100 where there is no ground
    bool kept(glm::vec2 p) const;                            // under a building, a wall or water
    std::vector<ObjectId> slabsIn(glm::vec2 lo, glm::vec2 hi) const;
    bool slab(ObjectId id) const { return ids_.count(id) > 0; }
    const std::vector<Slab>& slabs() const { return slabs_; }

private:
    void index();
    std::unordered_set<ObjectId> ids_;
    std::vector<int> near(const std::vector<std::vector<int>>& grid, glm::vec2 p) const;
    std::vector<Slab> slabs_, kept_;
    mutable std::vector<std::vector<int>> slabGrid_, keptGrid_;                   // by squares of 12 metres
    mutable size_t indexed_ = 0;
};

// All holes together.
class Pits {
public:
    explicit Pits(const Ground& g) : ground_(g) {}
    void clear() { holes_.clear(); open_.clear(); }
    void add(const Hole& h);
    const std::vector<Hole>& holes() const { return holes_; }
    float delta(glm::vec2 p) const;                          // how much higher than it was built the ground is here; below zero in a hole
    float height(glm::vec2 p) const { return ground_.height(p) + delta(p); }
    float share(glm::vec2 p) const;                          // above one half: this spot looks dug up
    bool open(glm::ivec2 block) const { return open_.count(key(block)) > 0; }
    const std::unordered_set<int>& blocks() const { return open_; }
    // The new ground of one tile, corners three by three.
    std::vector<glm::vec3> triangles(glm::ivec2 tile) const;
    static glm::vec2 corner(glm::ivec2 tile) { return kLo + kTile * glm::vec2(tile); }
    static std::pair<glm::ivec2, glm::ivec2> tiles(const Hole& h);            // first and last tile that a hole reaches

private:
    std::vector<const Hole*> around(glm::vec2 p) const;
    bool solid(glm::ivec2 block) const;                      // has ground everywhere
    const Ground& ground_;
    std::vector<Hole> holes_;
    std::unordered_set<int> open_;
};
constexpr float kReach = 1.5f;                               // how far a hole changes the ground, in shares of its radius
} // namespace fr::dig
