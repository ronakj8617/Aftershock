#pragma once

#include <cstdint>
#include <string_view>

namespace aftershock {

/// Lifecycle states of an asynchronous operation.
///
/// The state machine deliberately separates "cancellation requested" from
/// "cancelled": requesting cancellation does not imply the operation has been
/// cancelled. Completion and cancellation are modelled as racing events.
enum class OpState : std::uint8_t {
  Created,      ///< Constructed, not yet submitted.
  Submitted,    ///< Handed to the backend.
  Running,      ///< The backend has begun executing the operation.
  Cancelling,   ///< Cancellation has been requested but not yet resolved.
  Completed,    ///< Finished successfully (terminal outcome).
  Cancelled,    ///< Cancellation won the race (terminal outcome).
  Failed,       ///< Finished with an error (terminal outcome).
  Retired,      ///< Fully reclaimed; no further transitions are legal.
};

constexpr std::string_view to_string(OpState state) {
  switch (state) {
    case OpState::Created:
      return "Created";
    case OpState::Submitted:
      return "Submitted";
    case OpState::Running:
      return "Running";
    case OpState::Cancelling:
      return "Cancelling";
    case OpState::Completed:
      return "Completed";
    case OpState::Cancelled:
      return "Cancelled";
    case OpState::Failed:
      return "Failed";
    case OpState::Retired:
      return "Retired";
  }
  return "Unknown";
}

/// True for the three states that represent a final result of the operation.
/// A terminal-outcome operation still has to be retired.
constexpr bool is_terminal_outcome(OpState state) {
  return state == OpState::Completed || state == OpState::Cancelled ||
         state == OpState::Failed;
}

/// True once the operation has been fully reclaimed.
constexpr bool is_retired(OpState state) { return state == OpState::Retired; }

}  // namespace aftershock
