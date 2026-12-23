# Browser build 0.2.0 test report (2026-12-23)

## Passed
- 19 simulation tests (4,802 checks).
- 22 checks in Chrome with real key presses and pointer movement, inside a sandboxed frame that forbids all network requests:
  start, walk, look by arrow keys and pointer, both cameras, spawn, shape and material keys, pick up, throw, reset, slow motion,
  menu, pointer released and captured again.
- Menu pages, the High preset, settings kept after a reload, and opening index.html straight from disk.
- Processor time per frame with the picture made tiny: 3 ms here, 10 ms with Chrome slowed down four times. 60 FPS allows 16.7 ms.

## Not tested
- A real Chromebook or any real graphics chip. This machine draws in software, so its frame rate says nothing about yours.
