#pragma once
// What makes a building worth going into: stairs, walls with doorways between the rooms, lifts and furniture.
// Stairs, walls and lifts are parts of the building. Furniture stands loose on its floors.
#include "game/kit.h"
#include <functional>
#include <vector>

namespace fr {
// A closed flight of steps along x in the strip of floor it stands on. `mid` is the middle of the strip on its floor, `size` its length and width.
void addSteps(Kit& k, glm::vec3 mid, glm::vec2 size, float rise, float dir, int inside = 0, glm::vec3 paint = glm::vec3(0.58f, 0.57f, 0.55f));

void addPad(Kit& k, ObjectId below, glm::vec3 mid, glm::vec3 size);

struct Column { ObjectId id = kNoObject; float thick = 0; bool alone = false; };        // a column at the outer edge; alone: no other floor lies on it

// The floor above a square bay with the stairs that lead up to it: a slab over the inner half and steps in the outer one.
// `mid` is the middle of the bay on the lower floor and `over` how high the slab begins. Edges of the strip stay `keep` clear for the columns.
void addStairBay(Kit& k, glm::vec3 mid, float bay, float over, float slab, float keep, float dir, int inside, const Column& a, const Column& b);

// A thin wall with a doorway, on a floor and just short of the beam above it.
void addRoomWall(Kit& k, bool alongX, glm::vec3 mid, float clear, float room, bool doorLeft, int inside, glm::vec3 paint);

// Rooms on one floor of a building made of columns. `gap` gives the middle and the length of the space between two columns.
struct Span { float mid, clear; };
void addRooms(Kit& k, int nx, int nz, glm::vec2 corner, float bay, float y, float room, int storey, int inside, const std::function<Span(int, int, bool)>& gap);

// A lift with its door on the side of -z. All lifts above each other belong together: see District::hint.
void addLift(Kit& k, glm::vec3 at, bool inside);

enum class Item { Desk, Bed, Sofa, Shelf, Table, Chair, Plant, Counter, Cabinet };
struct Furniture { Item item; glm::vec3 at; bool alongX = true; bool turned = false; glm::quat rot{1, 0, 0, 0}; };      // turned: it faces the other way
void furnish(Destruction& d, glm::vec3 centre, const std::vector<Furniture>& list);    // starts a small site of its own: call it when the building is complete
// The same for one that stands in a tower: hidden together with it, as long as the tower is whole.
void furnishTower(Destruction& d, glm::vec3 centre, int tower, const std::vector<Furniture>& list);
// One bay of a tower with a purpose. `mid` is its middle on the floor.
enum class Room { Office, Meeting, Lounge, Bedroom, Archive, Lobby };
void furnishBay(std::vector<Furniture>& out, const Kit& k, glm::vec3 mid, float bay, Room room, int variant);
void officeFloor(std::vector<Furniture>& out, const Kit& k, int nx, int nz, glm::vec2 corner, float bay, float y, int storey, Item main, const std::function<bool(int, int)>& there = nullptr);
} // namespace fr
