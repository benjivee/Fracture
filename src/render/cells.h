#pragma once
#include "destruction/patterns.h"
#include "physics/dig.h"
#include "physics/land.h"
#include "render/body.h"

namespace fr {
int airPieces();                                             // see game/garage.h
// What a machine moves by itself, in metres around its joint (see render/airframe.h). Wheels and track plates are one unit in size, the wheel around x.
enum class MachinePart { Turret, TurretDark, Gun, GunDark, Rubber, Disc, Plate, House, HouseDark, HouseGlass, Count };
// Numbers for DrawItem::cell: a skin of an aircraft, a piece of the hills (land::pieces()), and the surface of the moving water.
inline int airCell(int mesh) { return cellMeshCount() + static_cast<int>(BodyPart::Count) + mesh; }      // of airMeshes()
inline int machineCell(MachinePart p) { return airCell(2 * airPieces()) + static_cast<int>(p); }
inline int landCell(int piece) { return machineCell(MachinePart::Count) + piece; }
inline int sheetCell(int which = 0) { return landCell(static_cast<int>(land::pieces().size())) + which; }     // 0: Red Canyon, 1: Harbor Bay, 2: the lava of Fire Mountain
inline glm::ivec2 sheetSize(int which) { return which == 2 ? land::kLava : which ? land::kBay : land::kWater; }
inline int pitCell(int slot) { return sheetCell(3) + slot; }        // new ground in and around craters, see physics/dig.h
} // namespace fr
