# Browser build 0.8.0 test report (2026-12-23)

## Passed
- 70 simulation tests, 6 of them new. Every vehicle is driven for four seconds and then into the workshop (117 parts): the racer knocks out 8,
  a car 7, the ram truck 28, the bulldozer 36 and the rocket truck 32.
- Balls, drums, columns, wheels and rocks break into pieces that fill their own shape, in all eight materials. Before 0.8.0 the pieces added up to a box.
- `drive.mjs`: getting in and out, steering, braking, every vehicle from the picker, and rockets, with real key presses in Chrome.
- Every gun, bomb and power tool is used on a real building and has to do its damage: four grenades
  break 38 of the workshop's 117 parts, four rockets 52, one timed bomb 116. The barn burns down when left alone and loses nothing when the
  extinguisher comes in time. Brick does not burn. A robot player still wins every job and challenge with three stars.
- `cover.mjs`: the start screen is gone for good once the game runs, and only comes back if the game stops with an error.
- `arms.mjs`: the picker and the new tools with real key presses in Chrome: guns, rockets, grenades, fire, winch, booster, air strike and laser.
- Checks in Chrome with real key presses: opening the board, a job won with the crane, one with four charges, a challenge lost on time,
  research, leaving a job, saving and loading, and going back to free play. The older checks of the controls, tools, machines and city still pass.
- Processor time per frame was measured in 0.5.0 with Chrome slowed down four times: about 11 ms while nothing moves, about 20 ms while
  the office collapses, 20 to 40 ms for the simulation while the largest tower comes down.

## Not tested
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.

## Known limits
- Progress is kept by the browser. It does not move to another computer.
- Time limits were set with a robot player and widened by hand. They may still be too easy or too hard for a person.
- At most 300 loose pieces are kept on Low. Older small rubble disappears first.
- When a whole tower lets go there is a short hitch.
- Repairing a tower while its rubble still slides can knock a pane out again. Keep the repair gun on it.
- Street lights glow at night but do not light the ground.
- Buildings have no stairs inside. The buildings beyond the walls and the crane frame cannot be broken.
- Fire burns timber only, and big explosions have a hitch: the slowest single step measured was 53 ms.
- At most 140 parts burn at the same time.
- Vehicles cannot be used during jobs, and at most 12 can be brought in at once.
- Rebar and sound do not exist yet.
