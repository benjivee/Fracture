#pragma once
// Turns a recording into bytes that can be kept in the browser, and back. Written field by field, so that newer versions of the game can still read old ones.
#include "game/recorder.h"
#include <cstdint>
#include <span>

namespace fr {
std::vector<uint8_t> toBytes(const Recorder::Clip& c);
std::shared_ptr<const Recorder::Clip> fromBytes(std::span<const uint8_t> b);      // nothing when they are damaged, or from a version that is too new
} // namespace fr
