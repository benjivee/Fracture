# FRACTURE

A destruction and physics sandbox for PC, written in C++ without a game engine.
This version is Stage 1: one test yard with real physics. **Nothing breaks yet**; destruction is Stage 2.

To play, and for the controls, see [PLAY.txt](PLAY.txt).

## Build it

You need CMake 3.24 or newer, Ninja, `glslangValidator`, and a C++20 compiler from the GCC family.
The other parts are downloaded at pinned versions the first time.

Windows program, built on Ubuntu:

    sudo apt install cmake ninja-build glslang-tools mingw-w64
    cmake -S . -B build-win -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/mingw-w64.cmake
    ninja -C build-win

Linux program: the same without the toolchain option, with the X11 development packages that SDL lists.
Building with Visual Studio has not been tried.

## Test it

    ninja -C build && build/fracture_tests

`FRACTURE --validate` turns on Vulkan's error checking. `FRACTURE --capture folder` plays fixed scenes and saves pictures;
set `FRACTURE_SHOTS=start,grab,throw` to choose some.

## Where things are

| Folder | What it does |
| --- | --- |
| `src/materials` | The eight materials: density, friction, bounce, look |
| `src/physics` | Physics world on Jolt: objects, ropes, fixed 60 Hz steps |
| `src/player` | Walking, jumping, crouching, both cameras |
| `src/tools` | Picking up, throwing, spawning |
| `src/game` | Main loop, test yard, screen display and menu |
| `src/render` | Vulkan renderer |
| `shaders` | Lighting, sky, generated material textures |
| `tests` | Automatic physics tests |
| `docs` | What was tested in each stage |
| `licences` | Licences of the open-source parts |

The simulation does not depend on the renderer, so it can be tested without a graphics card.
