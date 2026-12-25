#pragma once
// Weather: what it is, how it changes, and what it does to things. Wind pushes whatever is loose, rain puts fires out and makes
// roads slippery, lightning strikes the highest thing around. How it looks is up to the renderer, which gets `now()`.
#include "destruction/fire.h"

namespace fr {
enum class WeatherKind { Clear, Cloudy, Rain, Storm, Fog, Snow, Count };

class Weather {
public:
    static constexpr const char* kNames[] = {"Clear", "Cloudy", "Rain", "Storm", "Fog", "Snow"};
    struct State {
        float cover = 0;                                     // of the sky with cloud, 0 to 1
        float dark = 0;                                      // how heavy those clouds are
        float fog = 0;                                       // 0 clear air, 1 you see about fifty metres
        float rain = 0, snow = 0;                            // falling now
        float wind = 2;                                      // metres a second, before gusts
        float wet = 0, white = 0;                            // on the ground
    };
    struct Bolt { glm::vec3 at; float age = 0; bool near = true; };   // near: it hit something. Others only light up the clouds

    Weather(Physics& p, Destruction& d, Fire& f) : physics_(p), destruction_(d), fire_(f) {}
    void set(WeatherKind k, bool atOnce = false);
    void clear();                                            // back to a clear day, at once
    void step(glm::vec3 around);                             // one fixed physics step

    WeatherKind kind() const { return kind_; }
    const State& now() const { return now_; }
    State here(glm::vec3 at) const;                          // the same as one meets it there: rain falls as snow in the mountains, and little of either reaches the desert
    glm::vec3 wind(glm::vec3 at) const;                      // with gusts, metres a second
    float grip() const { return 1 - 0.30f * now_.wet - 0.45f * now_.white; }   // of tyres
    bool open(glm::vec3 at) const;                           // nothing overhead
    const std::vector<Bolt>& bolts() const { return bolts_; }
    std::vector<Bolt> takeBolts() { return std::exchange(fresh_, {}); }   // since the last call, for the thunder
    float flash() const;                                     // light of the lightning, 0 to 1
    glm::vec3 strike(glm::vec3 around, float reach);         // lightning, now. Returns where it hit

    bool changes = true;                                     // player settings: it turns into something else by itself
    float force = 1;                                         // of the wind
    bool calm = false;                                       // in a challenge the weather is only for show

private:
    void blow();
    void soak();
    float random() { return static_cast<float>(rng_()) / 4294967296.0f; }
    Physics& physics_;
    Destruction& destruction_;
    Fire& fire_;
    WeatherKind kind_ = WeatherKind::Clear;
    State now_;
    std::vector<Bolt> bolts_, fresh_;
    float left_ = 100, next_ = 6;                            // seconds until it changes, and until the next lightning
    float turn_ = 0.7f;                                      // where the wind goes, radians
    double time_ = 0;
    int tick_ = 0;
    ObjectId look_ = 0;
    std::mt19937 rng_{29};
};
} // namespace fr
