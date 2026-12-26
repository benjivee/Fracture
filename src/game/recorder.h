#pragma once
// Remembers the last minute of the world, the biggest collapse, and whatever the player chose to record, so that they can be watched again.
// It keeps the whole world as it was at the start, and after that only what changed: thirty times a second.
#include "game/cue.h"
#include "game/disasters.h"
#include "game/garage.h"
#include "game/slides.h"
#include <deque>
#include <memory>
#include <string>

namespace fr {
// The player's body, as it is drawn.
struct Walker { glm::vec3 feet{0}, velocity{0}, eye{0}; float yaw = 0, bodyYaw = 0, pitch = 0, stride = 0, crouch = 0; bool ground = true, carry = false, riding = false; };

class Recorder {
public:
    static constexpr int kEvery = 2, kRate = 30, kLongest = 60 * kRate;       // physics steps between two records; records a second; records kept
    static constexpr int kEvent = 180 * kRate, kBefore = 8 * kRate;          // longest collapse kept in one piece; how much of the time before it
    static constexpr size_t kMostBytes = 120u << 20;         // a very big collapse is kept for less time
    static constexpr size_t kTape = 320u << 20;              // for all recordings together: several minutes of collapses, or an hour of walking
    static constexpr size_t kTapes = 3;                      // recordings kept

    struct Pose { ObjectId id; glm::vec3 pos; int16_t rot[4]; };
    struct Tick {
        std::vector<Pose> poses;
        std::vector<ObjectId> gone, burning;
        std::vector<std::pair<ObjectId, Object>> made;       // new things, and things that changed their looks
        std::vector<Cue> cues;
        std::shared_ptr<const std::vector<Garage::Vehicle>> vehicles;           // the same list as long as nothing about them changes
        std::vector<Physics::Rope> ropes;
        std::optional<Disasters::Tornado> tornado;
        std::vector<Disasters::Meteor> meteors;
        std::vector<Disasters::Nuke> nukes;
        std::vector<Disasters::Cloud> clouds;
        std::vector<glm::vec3> scars;
        std::shared_ptr<const std::vector<uint8_t>> sheets[3];     // how deep the water is, see Flow::pack(); the same list as long as nothing moves. The second is the wave of a tsunami, and the snow in recordings from before 0.26
        Walker walker;
        int lost = 0;                                        // parts of buildings that were not whole
        bool fresh = false;                                  // the world was built again: `made` is all of it
        size_t bytes() const {
            return sizeof(Tick) + 64 + poses.size() * sizeof(Pose) + made.size() * sizeof(made[0]) + cues.size() * sizeof(Cue) + (gone.size() + burning.size()) * sizeof(ObjectId)
                 + ropes.size() * sizeof(Physics::Rope) + meteors.size() * sizeof(Disasters::Meteor)
                 + nukes.size() * sizeof(Disasters::Nuke) + clouds.size() * sizeof(Disasters::Cloud) + scars.size() * sizeof(glm::vec3) + own;
        }
        size_t own = 0;                                      // bytes of the list of vehicles, when this is the first to use it
    };
    struct World {
        std::vector<Object> objects;
        std::vector<Physics::Spot> spots;
        std::vector<float> soot;
        std::vector<ObjectId> moved;
        void apply(const Tick& t);
    };
    static Physics::Spot spot(const Object& o);              // where it is and how large, for what need not be drawn
    struct Clip {
        World start;                                         // before the first record
        std::vector<std::shared_ptr<const Tick>> ticks;
        int from = 0;                                        // where it gets interesting
        int lost = 0;                                        // parts of buildings that broke in it
        glm::vec3 middle{0};                                 // of what broke
        float spread = 10;                                   // how far around that, metres
        std::vector<glm::vec4> focus;                        // a recording: where to look in each second of it, and how far around
        std::string name;
        float seconds() const { return static_cast<float>(ticks.size()) / kRate; }
    };

    std::vector<Cue> cues;                                   // the game adds to these as it goes
    void step(const Physics& p, const Destruction& d, const Fire& f, const Garage& g, const Disasters& x, const Walker& w, const Slides* s = nullptr);   // after every physics step
    std::shared_ptr<const Clip> last() const;                // the last minute, or nothing
    std::shared_ptr<const Clip> best() const { return best_; }   // the biggest collapse so far, from what set it off until it lies still; a rebuild does not end it
    // Recording on purpose: everything from start to stop, also through a rebuild.
    void startTape();
    bool stopTape();     // false when it was too short to keep
    bool taping() const { return taping_; }
    float tapeSeconds() const { return static_cast<float>(tape_.ticks.size()) / kRate; }
    float tapeFull() const { return static_cast<float>(tapeBytes_) / static_cast<float>(kTape); }
    bool takeFull() { return std::exchange(full_, false); }  // it stopped by itself, because no more fits
    const std::deque<std::shared_ptr<const Clip>>& tapes() const { return tapes_; }        // the oldest first
    void drop(const std::shared_ptr<const Clip>& c);         // it is kept elsewhere now
    bool takeNews() { return std::exchange(news_, false); }  // a new best one was just kept
    size_t bytes() const { return bytes_; }

private:
    std::shared_ptr<const Clip> cut(size_t a, size_t b) const;
    static void study(Clip& c);                              // finds out where and when things broke
    void judge();
    void watch(const std::vector<int>& missing);
    void tape(const std::shared_ptr<const Tick>& t);
    World start_;
    std::deque<std::shared_ptr<const Tick>> ticks_;
    std::vector<uint32_t> mark_;                             // which record an object was last written in
    std::vector<ObjectId> before_;                           // what moved in the last record
    size_t bytes_ = 0;
    uint32_t number_ = 0;
    int era_ = -1, steps_ = 0, lost_ = 0;
    uint32_t eventAt_ = 0;                                   // the record in which a collapse began, or 0
    int eventMost_ = 0;                                      // most pieces moving at once in it
    uint32_t lastAt_ = 0, lastEnd_ = 0;                      // the one before it
    std::vector<int> eventBase_, lastBase_;                  // what each building had lost when they began
    std::deque<std::vector<int>> losses_;                    // the same, over the last second
    bool news_ = false;
    std::shared_ptr<const Clip> best_;
    std::shared_ptr<const std::vector<Garage::Vehicle>> cars_;
    std::shared_ptr<const std::vector<uint8_t>> sheet_, surge_, lava_;
    int sheetVersion_ = -1, surgeVersion_ = -1, lavaVersion_ = -1;
    Clip tape_;
    size_t tapeBytes_ = 0;
    bool taping_ = false, full_ = false;
    int tapeNumber_ = 0;
    std::deque<std::shared_ptr<const Clip>> tapes_;
    std::deque<size_t> tapeSizes_;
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
