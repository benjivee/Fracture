# FRACTURE

A destruction and physics sandbox that runs in the browser, written in C++ without a game engine and compiled to WebAssembly.
This version is Stage 1: one test yard with real physics. **Nothing breaks yet**; destruction is Stage 2.

To play, download [index.html](index.html) and open it in Chrome. It is the whole game in one file.
Controls are in [PLAY.txt](PLAY.txt).

## Build it

You need Linux (on a Chromebook: the Linux development environment), CMake 3.24 or newer, Ninja, Python 3 and Emscripten 7.0.5.
The other parts are downloaded at pinned versions the first time.

    git clone https://github.com/emscripten-core/emsdk && emsdk/emsdk install 7.0.5 && emsdk/emsdk activate 7.0.5
    source emsdk/emsdk_env.sh
    emcmake cmake -S . -B build-web -G Ninja
    ninja -C build-web

The result is one file, `build-web/index.html`.

## Test it

The simulation, with a normal C++20 compiler:

    cmake -S . -B build -G Ninja && ninja -C build && build/fracture_tests

The page, in Chrome, with real key presses inside a locked-down frame:

    (cd tests/browser && npm install)
    node tests/browser/srv.mjs &
    node tests/browser/play.mjs

`menu.mjs` checks the menu and saved settings, `cpu.mjs` measures processor time, `shots.mjs start third steel` saves pictures.

## Where things are

| Folder | What it does |
| --- | --- |
| `web` | The page: loading screen, keyboard, trackpad, full screen |
| `src/platform` | The few things the game asks of the page |
| `src/materials` | The eight materials: density, friction, bounce, strength, look |
| `src/physics` | Physics world on Jolt: objects, ropes, fixed 60 Hz steps |
| `src/structure` | Load solver for buildings. Tested, not in the game yet |
| `src/destruction` | Breaking and collapse. Not in the game yet |
| `src/player` | Walking, jumping, crouching, both cameras |
| `src/tools` | Picking up, throwing, spawning |
| `src/game` | Main loop, test yard, screen display and menu |
| `src/render` | WebGL 2 renderer |
| `shaders` | Lighting, sky, generated material textures |
| `tests` | Simulation tests; `tests/browser` plays the page |
