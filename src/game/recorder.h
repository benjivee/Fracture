#pragma once
// Remembers the last half minute of the world, and the biggest collapse, so that they can be watched again.
// It keeps the whole world as it was at the start, and after that only what changed: thirty times a second.
#include "game/cue.h"
#include "game/disasters.h"
#include "game/garage.h"
#include <deque>
#include <memory>

namespace fr {
// The player's body, as it is drawn.
struct Walker { glm::vec3 feet{0}, velocity{0}, eye{0}; float yaw = 0, bodyYaw = 0, pitch = 0, stride = 0, crouch = 0; bool ground = true, carry = false, riding = false; };

class Recorder {
public:
    static constexpr int kEvery = 2, kRate = 30, kLongest = 30 * kRate;       // physics steps between two records; records a second; records kept
    static constexpr size_t kMostBytes = 40u << 20;          // a very big collapse is kept for less time

    struct Pose { ObjectId id; glm::vec3 pos; int16_t rot[4]; };
    struct Tick {
        std::vector<Pose> poses;
        std::vector<ObjectId> gone, burning;
        std::vector<std::pair<ObjectId, Object>> made;       // new things, and things that changed their looks
        std::vector<Cue> cues;
        std::vector<Garage::Vehicle> vehicles;
        std::vector<Physics::Rope> ropes;
        std::optional<Disasters::Tornado> tornado;
        std::vector<Disasters::Meteor> meteors;
        Walker walker;
        int lost = 0;                                        // parts of buildings that were not whole
        size_t bytes() const { return sizeof(Tick) + poses.size() * sizeof(Pose) + made.size() * sizeof(made[0]) + cues.size() * sizeof(Cue); }
    };
    struct World {
        std::vector<Object> objects;
        std::vector<Physics::Spot> spots;
        std::vector<float> soot;
        std::vector<ObjectId> moved;
        void apply(const Tick& t);
    };
    struct Clip {
        World start;                                         // before the first record
        std::vector<std::shared_ptr<const Tick>> ticks;
        int from = 0;                                        // where it gets interesting
        int lost = 0;                                        // parts of buildings that broke in it
        glm::vec3 middle{0};                                 // of what broke
        float spread = 10;                                   // how far around that, metres
        float seconds() const { return static_cast<float>(ticks.size()) / kRate; }
    };

    std::vector<Cue> cues;                                   // the game adds to these as it goes
    void step(const Physics& p, const Destruction& d, const Fire& f, const Garage& g, const Disasters& x, const Walker& w);   // after every physics step
    std::shared_ptr<const Clip> last() const;                // the last half minute, or nothing
    std::shared_ptr<const Clip> best() const { return best_; }   // the biggest collapse so far; a rebuild does not end it
    bool takeNews() { return std::exchange(news_, false); }  // a new best one was just kept
    size_t bytes() const { return bytes_; }

private:
    std::shared_ptr<const Clip> cut(size_t a, size_t b) const;
    void judge();
    World start_;
    std::deque<std::shared_ptr<const Tick>> ticks_;
    std::vector<uint32_t> mark_;                             // which record an object was last written in
    std::vector<ObjectId> before_;                           // what moved in the last record
    size_t bytes_ = 0;
    uint32_t number_ = 0;
    int era_ = -1, steps_ = 0, lost_ = 0;
    int peak_ = 0;
    uint32_t peakAt_ = 0;
    bool news_ = false;
    std::shared_ptr<const Clip> best_;
};

// Runs a clip, forwards or to any moment of it.
class Playback {
public:
    explicit Playback(std::shared_ptr<const Recorder::Clip> c);
    const Recorder::Clip& clip() const { return *clip_; }
    const Recorder::World& world() const { return now_; }
    const Recorder::Tick& tick() const { return *clip_->ticks[static_cast<size_t>(done_ - 1)]; }
    const Recorder::Tick& tickBefore() const { return *clip_->ticks[static_cast<size_t>(std::max(done_ - 2, 0))]; }
    float at() const { return at_; }                         // in records, from 0
    float end() const { return static_cast<float>(clip_->ticks.size() - 1); }
    float share() const { return std::clamp(at_ - static_cast<float>(done_ - 2), 0.0f, 1.0f); }     // between the last two records
    // Goes to a moment. Returns the first record it had to add: everything from there to tick() is new to the eye and ear.
    int go(float at);

private:
    std::shared_ptr<const Recorder::Clip> clip_;
    Recorder::World now_;
    int done_ = 0;                                           // records in the world now
    float at_ = 0;
};
} // namespace fr
