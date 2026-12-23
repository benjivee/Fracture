#include "game/app.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstring>

int main(int argc, char** argv) {
    fr::Options o;
    for (int i = 1; i < argc; ++i) {
        if (!std::strcmp(argv[i], "--validate")) o.validate = true;
        else if (!std::strcmp(argv[i], "--capture") && i + 1 < argc) o.captureDir = argv[++i];
        else if (!std::strcmp(argv[i], "--size") && i + 1 < argc) SDL_sscanf(argv[++i], "%dx%d", &o.width, &o.height);
    }
    int code = 1;
    try {
        fr::App app(o);
        code = app.run();
    } catch (const std::exception& e) {
        SDL_Log("FRACTURE stopped: %s", e.what());
        if (o.captureDir.empty()) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "FRACTURE could not start", e.what(), nullptr);
    }
    SDL_Quit();
    return code;
}
