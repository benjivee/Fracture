#pragma once
#include "destruction/patterns.h"
#include "physics/land.h"
#include "render/body.h"

namespace fr {
// Numbers for DrawItem::cell: a piece of the hills (land::pieces()), and the surface of the moving water (0) and snow (1).
inline int landCell(int piece) { return cellMeshCount() + static_cast<int>(BodyPart::Count) + piece; }
inline int sheetCell(int which) { return landCell(static_cast<int>(land::pieces().size())) + which; }
inline glm::ivec2 sheetSize(int which) { return which ? land::kSnow : land::kWater; }
} // namespace fr
