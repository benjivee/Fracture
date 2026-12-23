# Stage 1 test report: Windows build 0.1.0, 2026-12-23 (retired, kept for the record)

## Passed
- 16 automatic tests (730 checks) on the Linux and the Windows builds: mass from density, falling speed, bounce and friction,
  stable stacks, walking and stairs, picking up in both views, weight limits, rotating, throwing, spawning limits, reset.
- Fixed scenes rendered with Vulkan's error checking on: no errors.
- Played with simulated keyboard and mouse on Linux: walk, look, change camera, spawn, pick up, throw, menu, gravity, full screen, reset, quit.
- The Windows program started, drew, spawned, used the menu and quit normally in Wine. With Vulkan missing it shows a clear message.
- Fixed on the way: a black square around shiny steel seen straight on (a rounding error in the lighting, spread by the glow).

## Not tested
- A real graphics card or a real Windows PC. The test machine draws in software, so its frame rate says nothing about a PC.
- How it feels to play.
- Mouse look in the Windows program: Wine reports wrong movement while the cursor is locked, also in a tiny program without any game code.

## Limits
- Nothing breaks yet. No sound. Settings on the Physics page return to normal at the next start.
