#pragma once

#include <cstdint>

namespace aftershock {

/// Unique identifier for an asynchronous operation.
using OperationId = std::uint64_t;

/// Identifier for a logical execution thread in the simulated schedule.
using ThreadId = std::uint32_t;

/// Virtual time, expressed in nanoseconds. The simulator never consults the
/// wall clock; all ordering derives from this value plus a monotonic sequence.
using VirtualTime = std::uint64_t;

/// Monotonic sequence number used to break ties between events that share a
/// virtual timestamp. Guarantees a total order and therefore determinism.
using EventSeq = std::uint64_t;

/// Identifier for a tracked buffer / resource.
using BufferId = std::uint64_t;

inline constexpr OperationId kInvalidOperationId = 0;
inline constexpr BufferId kInvalidBufferId = 0;

}  // namespace aftershock
