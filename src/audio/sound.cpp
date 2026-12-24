#include "audio/sound.h"
#include <emscripten.h>
#include <algorithm>
#include <cmath>

EM_JS(void, js_sound_start, (), { FractureSound.start(); });
EM_JS(void, js_sound_volume, (float v), { FractureSound.setVolume(v); });
EM_JS(void, js_sound_play, (int s, float gain, float rate, float pan, float cutoff, float delay), { FractureSound.play(s, gain, rate, pan, cutoff, delay); });
EM_JS(void, js_sound_loop, (int l, float gain, float rate, float pan, float cutoff), { FractureSound.loop(l, gain, rate, pan, cutoff); });
EM_JS(int, js_sound_count, (int loops), { return (loops ? FractureSound.loopNames : FractureSound.onceNames).length; });

namespace fr {
namespace {
constexpr int kPerFrame = 6;                                 // new sounds a frame
constexpr float kSpeed = 343;                                // metres a second: a distant blast is seen first and heard later
}

void Sound::start() { js_sound_start(); }
bool Sound::matches() { return js_sound_count(0) == static_cast<int>(Snd::Count) && js_sound_count(1) == static_cast<int>(Loop::Count); }

void Sound::listen(glm::vec3 ear, glm::vec3 right, float time) {
    ear_ = ear;
    right_ = right;
    time_ = std::clamp(time, 0.4f, 1.6f);
    for (float& l : last_) l *= 0.80f;
    for (Run& r : runs_) r.on = false;
}

Sound::Heard Sound::hear(glm::vec3 at, float loud, float reach) const {
    const glm::vec3 v = at - ear_;
    const float d = glm::length(v), near = 1 / (1 + (d / reach) * (d / reach) * 0.4f + d / reach * 0.6f);
    // Distance takes the bright part away first. Close by, a sound comes from both sides.
    return {loud * near, d < 0.01f ? 0 : glm::clamp(glm::dot(v / d, right_) * std::min(1.0f, d / 3) * 0.85f, -1.0f, 1.0f), std::max(260.0f, 20000 / (1 + d / 14)), std::min(d / kSpeed, 0.7f)};
}

void Sound::play(Snd s, glm::vec3 at, float loud, float pitch, float reach) {
    if (log && loud > 0.08f) log->push_back({Cue::Note, static_cast<int>(s), 0, false, at, glm::vec3(0), loud, pitch, {reach, 0, 0, 0}});
    const Heard h = hear(at, loud, reach);
    if (h.gain > 0.012f) notes_.push_back({s, h.gain, pitch, h.pan, h.cutoff, h.delay});
}
void Sound::here(Snd s, float loud, float pitch) { notes_.push_back({s, loud, pitch, 0, 20000, 0}); }

void Sound::hum(Loop l, float loud, float pitch) { hum(l, ear_, loud, pitch); }
void Sound::hum(Loop l, glm::vec3 at, float loud, float pitch, float reach) {
    if (log && (l == Loop::Rumble || l == Loop::Booster || l == Loop::Fire || (l == Loop::Wind && at != ear_))) log->push_back({Cue::Hum, static_cast<int>(l), 0, false, at, glm::vec3(0), loud, pitch, {l == Loop::Rumble ? 60.0f : reach, 0, 0, 0}});
    const Heard h = hear(at, loud, reach);
    Run& r = runs_[static_cast<size_t>(l)];
    if (r.on && r.gain >= h.gain) return;                    // two of the same kind: the louder one counts
    r = {h.gain, pitch, h.pan, h.cutoff, true};
}

void Sound::flush() {
    const float v = muted ? 0 : volume;
    if (v != set_) js_sound_volume(set_ = v);
    std::sort(notes_.begin(), notes_.end(), [](const Note& a, const Note& b) { return a.gain > b.gain; });
    int n = 0;
    for (const Note& k : notes_) {
        if (n >= kPerFrame || v <= 0) break;
        float& last = last_[static_cast<size_t>(k.s)];
        if (k.gain < last * 0.55f) continue;                 // drowned by the same sound a moment ago
        last = std::max(last, k.gain);
        seed_ = seed_ * 1664525u + 1013904223u;
        const float vary = 0.92f + 0.16f * static_cast<float>(seed_ >> 8) / 16777216.0f;
        js_sound_play(static_cast<int>(k.s), std::min(k.gain, 1.6f), k.rate * vary * time_, k.pan, k.cutoff, k.delay);
        ++n;
    }
    notes_.clear();
    for (size_t i = 0; i < runs_.size(); ++i) {
        Run& r = runs_[i];
        if (!r.on && r.gain == 0) continue;
        if (!r.on) r.gain = 0;                               // told once that it is over
        js_sound_loop(static_cast<int>(i), r.gain, r.rate * time_, r.pan, r.cutoff);
    }
}
} // namespace fr
