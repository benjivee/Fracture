#pragma once
// The skins of what flies, and of the tank and the wrecking crane: bodies, wings, fins, engines and canopies, each cut from the smooth outline of the whole aircraft,
// so that the pieces the physics knows (garage.cpp) join without steps. When one breaks off, it is still that piece of the aircraft.
#include "game/garage.h"
#include "render/meshes.h"

namespace fr {
struct AirMesh { std::vector<Vertex> v; std::vector<uint32_t> ix; };
// Two for each piece of each aircraft, in the order of airPiece(): its painted skin, and its dark parts such as fans, legs and seats. Either can be empty.
// They fit the box of the piece, with the nose at +x. After them come the parts of machines that turn, see MachinePart in render/cells.h.
const std::vector<AirMesh>& airMeshes();
} // namespace fr
