#pragma once
// Every tool: what it is called, what it does and which key it sits on. Keys 1 to 6 each hold a small set, so the
// left hand never has to leave W A S D.
#include <string>
#include <vector>

namespace fr {
// The order is fixed: saved games and challenges refer to it. The sets below decide what the player sees.
enum class Tool : int {
    Hands, Gravity, Hammer, Charges, Cutter, Repair, Scanner, Build,
    Winch, Booster, Drill, Laser, Scatter, Rifle, Rotary, Cannon, Grenade, Rocket, Bomb, Nitro, Strike, Flame, Extinguisher, Pipe, Count
};
constexpr int kToolCount = static_cast<int>(Tool::Count);

struct ToolInfo { const char *name, *use, *about; };
const ToolInfo& info(Tool t);
struct ToolSet { const char* name; std::vector<Tool> tools; };
const std::vector<ToolSet>& toolSets();
int setOf(Tool t);
} // namespace fr
