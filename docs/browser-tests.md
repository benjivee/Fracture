# Browser build 0.5.0 test report (2026-12-23)

## Passed
- 33 simulation tests. All 26 buildings stand still. Twelve kinds of city building come down when their base is blown out, and the
  repair gun brings back every part. One small charge takes out a part of a building, not all of it. A tower blown off its
  foundation does not stay standing on its own legs.
- Checks in Chrome with real key presses: the controls, every tool, every machine, and a tour of the city: through the gate, up the
  footbridge, charges on the tower, a car on the gravity gun, the petrol pumps, and repairing the station.
- Processor time per frame with Chrome slowed down four times and a tiny picture: about 11 ms while nothing moves (5.5 ms in 0.4.0),
  about 20 ms while the office collapses. While the largest tower comes down the simulation alone takes 20 to 40 ms.

## Not tested
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.

## Known limits
- At most 300 loose pieces are kept on Low. Older small rubble disappears first.
- When a whole tower lets go there is a short hitch.
- Repairing a tower while its rubble still slides can knock a pane out again. Keep the repair gun on it.
- Street lights glow at night but do not light the ground.
- Buildings have no stairs inside. The buildings beyond the walls and the crane frame cannot be broken.
- Rebar, fire, sound and driving do not exist yet.
