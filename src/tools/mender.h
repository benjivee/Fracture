#pragma once
// The repair gun. It rebuilds what it points at, one part after another, from the ground up.
#include "destruction/destruction.h"
#include "tools/grabber.h"

namespace fr {
class Mender {
public:
    static constexpr float kReach = 16;
    Mender(Physics& p, Destruction& d) : physics_(p), destruction_(d) {}
    enum class Result { Idle, Working, Done };               // Done is reported once
    Result step(const Aim& aim, bool held);                  // one fixed physics step
    std::optional<glm::vec3> beam() const { return beam_; }  // where it is working
    int site() const { return site_; }
    float speed = 1;                                         // better with research

private:
    Physics& physics_;
    Destruction& destruction_;
    std::optional<glm::vec3> beam_;
    int wait_ = 0, site_ = -1;
    bool told_ = false;
};
} // namespace fr
