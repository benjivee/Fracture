#!/usr/bin/env python3
"""Makes assets/icons.ttf and src/game/icons.h from the font of the npm package lucide-static. Needs fonttools.
   python3 tools/make_icons.py <package/font folder>"""
import json, pathlib, sys
from fontTools import subset
from fontTools.ttLib import TTFont

WANT = """activity anchor arrow-up-down award bed bell biohazard blocks bolt bomb box brick-wall building building-2 bus cable camera car castle check chevron-left
chevron-right church circle circle-help clapperboard clock cloud cloud-fog cloud-lightning cloud-rain cog construction container crosshair crown
cylinder dam disc-3 door-open drill droplets eye factory feather fence film fire-extinguisher fish fishing-hook flag flame footprints forklift
fuel gamepad-2 gauge gem globe grape hammer hand hard-hat helicopter history hospital hotel house info keyboard lamp-desk landmark laser layers
lightbulb link log-out magnet map map-pin maximize medal menu minimize minus monitor mountain mouse-pointer-click move navigation orbit package
pause pencil plane plane-takeoff play plus radar radiation rocket rotate-ccw sailboat save scan-eye school scissors search settings shield ship
ship-wheel shopping-cart skull sliders-horizontal snowflake sparkles square square-parking star store sun swords tangent target tent-tree
theater timer tornado tower-control toy-brick tractor train-front trash-2 tree-pine trees trophy truck video volume-2 volume-x warehouse waves
weight wheat wind wrench x zap""".split()

root, src = pathlib.Path(__file__).resolve().parent.parent, pathlib.Path(sys.argv[1])
codes = {k: v if isinstance(v, int) else int(v, 16) for k, v in json.loads((src / "codepoints.json").read_text()).items()}
font = TTFont(src / "lucide.ttf")
for table in ("GSUB", "GPOS", "GDEF"):
    if table in font:
        del font[table]
options = subset.Options()
options.hinting = False
options.drop_tables += ["name"]
s = subset.Subsetter(options)
s.populate(unicodes=[codes[w] for w in WANT])
s.subset(font)
(root / "assets").mkdir(exist_ok=True)
font.save(root / "assets/icons.ttf")
lines = ["#pragma once", "// The pictures in the interface font: Lucide (assets/icons-LICENSE.txt), only the ones used here. Made by tools/make_icons.py.", "", "namespace fr::icon {"]
for w in WANT:
    text = "".join(f"\\x{b:02X}" for b in chr(codes[w]).encode())
    lines.append(f'constexpr const char k{"".join(p.capitalize() for p in w.split("-"))}[] = "{text}";')
(root / "src/game/icons.h").write_text("\n".join(lines + ["} // namespace fr::icon", ""]))
