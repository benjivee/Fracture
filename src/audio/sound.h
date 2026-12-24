#pragma once
// Decides what is heard: how loud, how high, from which side and how muffled. web/sound.js makes the sounds and plays them.
#include "game/cue.h"
#include <glm/glm.hpp>
#include <array>
#include <vector>

namespace fr {
// Both lists are in the order of the names in web/sound.js. A browser test compares them.
enum class Snd {
    Blast, Concrete, Brick, Wood, Steel, Glass, Soft, KnockStone, KnockWood, KnockSteel, KnockGlass, Groan, Scatter, Rifle, Rotary, Cannon, Launch,
    Swish, Click, Beep, Step, StepSoft, Mend, Award, Lost, Whistle, Thunder, Splash, Bell, Count
};
enum class Loop { City, Wind, Rumble, Engine, Diesel, Tracks, Skid, Fire, Torch, Laser, Cutter, Drill, Booster, Winch, Siren, Rain, Waves, Count };

class Sound {
public:
    float volume = 0.8f;                                     // player settings
    bool muted = false;
    std::vector<Cue>* log = nullptr;                         // what is heard from a place is noted here, for the replays

    void start();                                            // from a click or a key, or the browser refuses
    void listen(glm::vec3 ear, glm::vec3 right, float time); // once a frame, first. time: 1 normal, less in slow motion
    // reach: metres at which it has half its loudness
    void play(Snd s, glm::vec3 at, float loud, float pitch = 1, float reach = 9);
    void here(Snd s, float loud, float pitch = 1);           // not from any place: tools in hand, signals
    void hum(Loop l, float loud, float pitch = 1);           // a running sound. It stops when it is not asked for again
    void hum(Loop l, glm::vec3 at, float loud, float pitch = 1, float reach = 9);
    void flush();                                            // once a frame, last

    static bool matches();                                   // the lists here and on the page are the same

private:
    struct Heard { float gain, pan, cutoff, delay; };
    Heard hear(glm::vec3 at, float loud, float reach) const;
    struct Note { Snd s; float gain, rate, pan, cutoff, delay; };
    struct Run { float gain = 0, rate = 1, pan = 0, cutoff = 20000; bool on = false; };
    std::vector<Note> notes_;
    std::array<Run, static_cast<size_t>(Loop::Count)> runs_{};
    std::array<float, static_cast<size_t>(Snd::Count)> last_{};      // how loud each sound still is, so that a hundred at once become a few
    glm::vec3 ear_{0}, right_{1, 0, 0};
    float time_ = 1, set_ = -1;
    unsigned seed_ = 3;
};
} // namespace fr
