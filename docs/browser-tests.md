# Browser build 0.4.0 test report (2026-12-23)

## Passed
- 30 simulation tests. All seven buildings stand still. Factory, warehouse, workshop, chimney and water tower each come down when
  their base is blown out, and the repair gun brings back every part. The crane breaks the gatehouse, the belt carries its load, the door opens, and
  eight fuel drums set each other off.
- 47 checks in Chrome with real key presses: walking, looking, both cameras, spawning, throwing, the menu, and every tool and machine, the quick picker on Q and the keys around W A S D.
- Processor time per frame with Chrome slowed down four times and a tiny picture: about 5.5 ms while nothing moves (9 ms in 0.3.0),
  5 to 18 ms while one side of the office collapses, 22 to 30 ms after 6 kg of explosives.

## Not tested
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.

## Known limits
- At most 300 loose pieces are kept on Low. Older small rubble disappears first.
- Street lights glow at night but do not light the ground.
- The works outside the wall, the containers and the crane frame cannot be broken.
- Rebar, fire and sound do not exist yet.
