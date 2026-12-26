#pragma once
// A sheet of water or snow that runs downhill: the shallow water equations on a grid, with the speeds kept on the borders between the
// squares. Water spreads until it is level. Snow has friction with the ground, so it stops, and lies where it stopped.
#include <algorithm>
#include <cstdint>
#include <glm/glm.hpp>
#include <optional>
#include <vector>

namespace fr {
class Flow {
public:
    struct Style {
        float grip = 0;                                      // friction with the ground, as a share of the weight: 0 for water
        float drag = 0.0011f;                                // of speed: the ground slows a thin sheet more than a deep one
        float pull = 1;                                      // how much of gravity drives it
        float dense = 1000;                                  // kilograms a cubic metre
        float fast = 26;                                     // metres a second at most
    };
    Flow(glm::vec2 low, float size, int wide, int high, Style s);
    glm::vec2 lo;
    float step;
    int w, h;
    Style style;
    std::vector<float> bed, deep, rough;                     // rough: extra drag, where buildings stand
    std::vector<uint8_t> held;                               // squares that do not move yet
    std::vector<uint8_t> brook;                              // squares that are drawn wet even when nothing has run there: a river that never dries up
    bool awake = false;
    float speed = 0;                                         // the fastest square in the last step

    void run(float dt, float gravity);
    size_t cell(int i, int j) const { return static_cast<size_t>(j * w + i); }
    glm::vec2 middle(int i, int j) const { return lo + step * glm::vec2(static_cast<float>(i) + 0.5f, static_cast<float>(j) + 0.5f); }
    std::optional<size_t> find(glm::vec2 p) const {
        const int i = static_cast<int>(std::floor((p.x - lo.x) / step)), j = static_cast<int>(std::floor((p.y - lo.y) / step));
        if (i < 0 || j < 0 || i >= w || j >= h) return std::nullopt;
        return cell(i, j);
    }
    float top(glm::vec2 p) const;                            // the surface, smooth between the squares; the ground where it is dry
    float depth(glm::vec2 p) const { const auto c = find(p); return c ? deep[*c] : 0; }
    glm::vec2 velocity(size_t c) const { const size_t i = c % static_cast<size_t>(w), j = c / static_cast<size_t>(w); return {(u_[c + j] + u_[c + j + 1]) * 0.5f, (v_[c] + v_[c + static_cast<size_t>(w)]) * 0.5f * (i < static_cast<size_t>(w) ? 1.0f : 0.0f)}; }
    glm::vec2 velocity(glm::vec2 p) const { const auto c = find(p); return c ? velocity(*c) : glm::vec2(0); }
    double volume() const;
    // Sets the speed across the borders of row j towards smaller z, for waves that come in from outside.
    void drive(int i, int j, float towards) { v(i, j) = towards; }
    void still();                                            // stops everything
    // Depths in tenths of a metre, for the recordings.
    std::vector<uint8_t> pack() const;

private:
    float& u(int i, int j) { return u_[static_cast<size_t>(j * (w + 1) + i)]; }              // between square i-1 and i
    float& v(int i, int j) { return v_[static_cast<size_t>(j * w + i)]; }                    // between square j-1 and j
    std::vector<float> u_, v_, un_, vn_, out_;
};
} // namespace fr
