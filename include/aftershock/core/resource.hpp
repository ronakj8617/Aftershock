#pragma once

#include <cstdint>
#include <string_view>

#include "aftershock/core/ids.hpp"

namespace aftershock {

/// Lifecycle of a tracked buffer / resource.
///
/// The simulator does not manage real memory; it tracks ownership so that
/// lifetime violations (release while an operation may still complete, or
/// completion after release) can be detected logically.
enum class ResourceState : std::uint8_t {
  Allocated,
  Released,
};

constexpr std::string_view to_string(ResourceState state) {
  switch (state) {
    case ResourceState::Allocated:
      return "Allocated";
    case ResourceState::Released:
      return "Released";
  }
  return "Unknown";
}

/// A tracked buffer and its lifetime.
struct BufferRecord {
  BufferId id = kInvalidBufferId;
  ResourceState state = ResourceState::Allocated;
  VirtualTime alloc_time = 0;
  VirtualTime release_time = 0;
};

}  // namespace aftershock
