#pragma once
// Buildings of any outline: a plan of corners and floor pieces, carried up level by level by columns and beams.
// Round, curved, L-shaped, cross-shaped, stepped, tapered or twisted, it is always made of parts that hold each other up.
#include "game/city_buildings.h"
#include "game/interiors.h"
#include "game/kit.h"
#include <functional>
#include <numeric>
#include <vector>

namespace fr {
struct Shape {
    struct Cell { int n[4]; };                               // its corners in order round it; the sides 0-1 and 2-3 are parallel
    std::vector<glm::vec2> node;
    std::vector<Cell> cells;
    float disc = 0;                                          // a round floor in the middle, inside of the innermost corners
    bool square = true;                                      // all corners are right angles
};
// `there` leaves pieces out: an L, a U, a cross, a courtyard.
Shape gridShape(int nx, int nz, glm::vec2 bay, const std::function<bool(int, int)>& there = nullptr);
Shape ringShape(int sides, float inner, float outer, bool disc = true);
Shape arcShape(int cells, int rows, float bay, float deep, float angle);      // a crescent, `angle` altogether, open to -z; negative bends it the other way
Shape waveShape(int cells, float bay, float deep, float angle);              // first one way, then the other
Shape stadiumShape(int cells, float bay, float deep, int round);              // a straight middle with round ends

enum class Skin { Glass, Stone, Banded, Barrier, Bare };
enum class Top { Plain, Mast, Dome, Cone, Crown, Garden, Slope, Pyramid, Ring };
struct ShapeSpec {
    const char* name;
    Shape plan;
    int levels;
    float level;                                             // metres
    Skin skin;
    glm::vec3 paint, frame{0.30f, 0.32f, 0.34f};
    Top top = Top::Plain;
    float yaw = 0;                                           // 0: the way in is at -z
    std::function<bool(int cell, int level)> there = nullptr;     // terraces: which pieces are still there on a level. What is gone stays gone above.
    std::function<float(int level)> wide = nullptr;          // narrower or wider than the plan
    float twist = 0;                                         // radians from level to level
    int lift = -1;                                           // the piece with the lift. -1: in the round middle
    float mast = 0, heavy = 1;
    bool beds = false;
};
float buildShape(Destruction& d, const ShapeSpec& s, glm::vec3 at);          // returns the height of the roof
float addShape(Destruction& d, const ShapeSpec& s, glm::vec3 at, std::vector<std::vector<Furniture>>& inside);     // the same without a site and furniture of its own

// Roofs, on anything. `at`: the middle of what they stand on. The ridge runs along x, except where the name says otherwise.
enum class Roof { None, Gable, Across, Hip, Mansard, Shed, Gambrel, Pyramid, Vault, Butterfly, Saltbox, Saw, Barrels, Monitor };
void addRoof(Kit& k, Roof kind, glm::vec3 at, float L, float D, float high, glm::vec3 paint, bool metal = false, int pieces = 2);
void addDome(Kit& k, glm::vec3 at, float r, float high, glm::vec3 paint, int courses = 5, bool finial = true);
void addCone(Kit& k, glm::vec3 at, float r, float high, glm::vec3 paint, int courses = 3);
} // namespace fr
