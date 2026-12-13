#pragma once

#include <cstdint>
#include <string_view>

#include "aftershock/core/ids.hpp"

namespace aftershock {

/// Kinds of events that can appear in a schedule and a trace.
enum class EventKind : std::uint8_t {
  Submit,            ///< Operation handed to the backend.
  Start,             ///< Backend begins executing the operation.
  Completion,        ///< Backend reports the operation finished.
  CancelRequest,     ///< Application requests cancellation.
  CancelTakeEffect,  ///< Cancellation is resolved by the backend.
  Retire,            ///< Operation slot reclaimed.
  Alloc,             ///< Buffer allocated.
  Release,           ///< Buffer released by the application.
  Shutdown,          ///< Engine shutdown requested.
  Custom,            ///< Application-defined event.
};

constexpr std::string_view to_string(EventKind kind) {
  switch (kind) {
    case EventKind::Submit:
      return "Submit";
    case EventKind::Start:
      return "Start";
    case EventKind::Completion:
      return "Completion";
    case EventKind::CancelRequest:
      return "CancelRequest";
    case EventKind::CancelTakeEffect:
      return "CancelTakeEffect";
    case EventKind::Retire:
      return "Retire";
    case EventKind::Alloc:
      return "Alloc";
    case EventKind::Release:
      return "Release";
    case EventKind::Shutdown:
      return "Shutdown";
    case EventKind::Custom:
      return "Custom";
  }
  return "Unknown";
}

/// Inverse of to_string(EventKind); unknown names map to EventKind::Custom.
constexpr EventKind event_kind_from_string(std::string_view name) {
  if (name == "Submit") {
    return EventKind::Submit;
  }
  if (name == "Start") {
    return EventKind::Start;
  }
  if (name == "Completion") {
    return EventKind::Completion;
  }
  if (name == "CancelRequest") {
    return EventKind::CancelRequest;
  }
  if (name == "CancelTakeEffect") {
    return EventKind::CancelTakeEffect;
  }
  if (name == "Retire") {
    return EventKind::Retire;
  }
  if (name == "Alloc") {
    return EventKind::Alloc;
  }
  if (name == "Release") {
    return EventKind::Release;
  }
  if (name == "Shutdown") {
    return EventKind::Shutdown;
  }
  return EventKind::Custom;
}

/// A scheduled event. Ordering is by (time, seq); `seq` is assigned by the
/// scheduler on insertion and guarantees a total order for equal timestamps.
struct Event {
  VirtualTime time = 0;
  EventSeq seq = 0;
  EventKind kind = EventKind::Custom;
  OperationId op = kInvalidOperationId;
  BufferId buffer = kInvalidBufferId;
  std::int64_t payload = 0;
};

/// Comparator turning a std::priority_queue into a min-heap on (time, seq).
struct EventCompare {
  bool operator()(const Event& a, const Event& b) const {
    if (a.time != b.time) {
      return a.time > b.time;
    }
    return a.seq > b.seq;
  }
};

}  // namespace aftershock
