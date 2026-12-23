# Browser build 0.6.0 test report (2026-12-23)

## Passed
- 58 simulation tests. In 23 of them a robot player does every job and challenge with the real tools and the kit of a new player,
  and gets three stars on each. Others check that jobs can be lost, that no job starts inside something, and the money, research and saving.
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
- Rebar, fire, sound and driving do not exist yet.
