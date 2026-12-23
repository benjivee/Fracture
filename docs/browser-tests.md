# Browser build 0.3.0 test report (2026-12-23)

## Passed
- 26 simulation tests. The building stands still for ten minutes with 35% of its strength in use, and the ground
  carries its weight within 1%. Losing one beam changes nothing. Losing one corner column changes nothing either, because the
  floor still has three good corners. Losing two neighbouring ground columns and the ground walls on that side drops that side only. Losing all three
  columns of one side brings that side down. A rebuild is exactly the same as the first building.
- 31 checks in Chrome with real key presses and pointer movement, inside a sandboxed frame that forbids all network requests.
  They cover walking, looking, both cameras, spawning, picking up, throwing, the menu, all three breaking tools and the rebuild.
- Processor time per frame with Chrome slowed down four times and a tiny picture: about 9 ms while nothing moves, 25 ms while one side
  collapses, 30 to 40 ms after 6 kg of explosives. To keep the picture smooth, time runs slower during the biggest collapses.

## Not tested
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.

## Known limits
- At most 300 loose pieces are kept on Low. Older small rubble disappears first.
- Walls break into clumps of bricks, not single bricks.
- Rebar, fire and sound do not exist yet.
