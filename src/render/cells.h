#pragma once
#include "destruction/patterns.h"
#include "physics/dig.h"
#include "physics/land.h"
#include "render/body.h"

namespace fr {
// Numbers for DrawItem::cell: a piece of the hills (land::pieces()), and the surface of the moving water.
inline int landCell(int piece) { return cellMeshCount() + static_cast<int>(BodyPart::Count) + piece; }
inline int sheetCell() { return landCell(static_cast<int>(land::pieces().size())); }
inline int pitCell(int slot) { return sheetCell() + 1 + slot; }        // new ground in and around craters, see physics/dig.h
} // namespace fr
