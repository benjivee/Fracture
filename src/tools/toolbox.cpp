#include "tools/toolbox.h"

namespace fr {
const ToolInfo& info(Tool t) {
    static const ToolInfo list[] = {
        {"Hands", "Click  pick up, throw", "Picks up and throws loose objects. {E} does this with any tool."},
        {"Gravity gun", "Click  pull in, or push away", "Pulls in loose things from 26 m away, even heavy ones, and launches them. With nothing in reach it pushes."},
        {"Sledgehammer", "Click  swing", "Cracks and breaks what you hit. Three blows go through a concrete column."},
        {"Charges", "Click  place   |   {R}  blow up", "Sticks where you point. Place up to 12, stand back, then press {R}. Click one to take it back."},
        {"Cutter", "Hold click or {F}  cut through", "Hold it on a part. Steel comes off at its nearest joint, everything else is cut through."},
        {"Repair gun", "Hold click or {F}  rebuild", "Hold it on a damaged building, or on the ground where it stood. It rebuilds from the bottom up and props the rest meanwhile."},
        {"Scanner", "Point at a building", "Colours every part by how much of its strength is in use. Red parts are about to give way."},
        {"Builder", "Click  build   |   {R}  turn   |   {Q}  piece", "Builds with real parts that carry load. {Q} chooses the piece and the material. {X} removes a part."},
        {"Winch", "Click two spots   |   {R}  reel in", "Click one spot, then another, to stretch a cable between them. {R} reels all cables in and pulls until something gives. {X} takes them away."},
        {"Booster", "Click  stick on   |   {R}  ignite", "A rocket motor that pushes away from you. Stick up to 10 on anything and press {R}. {X} takes them away."},
        {"Jackhammer", "Hold click or {F}  drill", "Eats through brick and concrete as long as you hold it."},
        {"Laser", "Hold click or {F}  slice", "Slices through anything up to 70 m away and sets wood on fire. Sweep it slowly."},
        {"Scattergun", "Click  fire", "Nine pellets that spread out. Tears walls open up close."},
        {"Rifle", "Click  fire", "One heavy round that goes straight through up to five things in a row, 200 m away."},
        {"Rotary gun", "Hold click or {F}  fire", "Fifteen rounds a second. Chews its way along a wall."},
        {"Cannon", "Click  fire", "Shoots a solid steel ball that weighs 200 kg."},
        {"Grenades", "Click  throw", "Bounces and rolls, and goes off after two and a half seconds. Aim up to throw further."},
        {"Rocket launcher", "Click  fire", "A rocket that flies straight and explodes on the first thing it meets."},
        {"Timed bomb", "Click  place, then run", "Five times a charge. It goes off five seconds after you put it down."},
        {"Nitro can", "Click  put down", "Goes off when something hits it hard: a bullet, a fall, a fire or another blast. Stack them up."},
        {"Air strike", "Click  mark the spot", "Eight bombs come down in a line, across the way you look, two seconds after you mark it."},
        {"Flamethrower", "Hold click or {F}  burn", "Sets wood, plastic and rubber on fire. Fire spreads, eats the wood and sets off fuel. Brick, steel and concrete do not burn."},
        {"Extinguisher", "Hold click or {F}  put out", "Puts fires out and cools what is about to catch."},
        {"Pipe bombs", "Click  throw", "Flies in an arc and goes off the moment it hits something. Twice as strong as a grenade, so throw it far."},
    };
    return list[static_cast<int>(t)];
}
const std::vector<ToolSet>& toolSets() {
    using enum Tool;
    static const std::vector<ToolSet> sets{
        {"Move", {Hands, Gravity, Winch, Booster}},
        {"Break", {Hammer, Drill, Cutter, Laser}},
        {"Guns", {Scatter, Rifle, Rotary, Cannon}},
        {"Explosives", {Charges, Grenade, Pipe, Rocket, Bomb, Nitro, Strike}},
        {"Fire", {Flame, Extinguisher}},
        {"Build", {Repair, Scanner, Build}},
    };
    return sets;
}
int setOf(Tool t) {
    for (size_t s = 0; s < toolSets().size(); ++s) for (Tool k : toolSets()[s].tools) if (k == t) return static_cast<int>(s);
    return 0;
}
} // namespace fr
