#pragma once

#include "aftershock/core/state.hpp"

namespace aftershock {

/// The complete, explicit transition table for the operation state machine.
///
/// This is the single source of truth for what the verifier considers legal.
/// Any transition not listed here is a violation.
///
///   Created     -> Submitted | Failed
///   Submitted   -> Running | Cancelling | Completed | Cancelled | Failed
///   Running     -> Cancelling | Completed | Cancelled | Failed
///   Cancelling  -> Completed | Cancelled | Failed
///   Completed   -> Retired
///   Cancelled   -> Retired
///   Failed      -> Retired
///   Retired     -> (none)
constexpr bool is_legal_transition(OpState from, OpState to) {
  switch (from) {
    case OpState::Created:
      return to == OpState::Submitted || to == OpState::Failed;
    case OpState::Submitted:
      return to == OpState::Running || to == OpState::Cancelling ||
             to == OpState::Completed || to == OpState::Cancelled ||
             to == OpState::Failed;
    case OpState::Running:
      return to == OpState::Cancelling || to == OpState::Completed ||
             to == OpState::Cancelled || to == OpState::Failed;
    case OpState::Cancelling:
      return to == OpState::Completed || to == OpState::Cancelled ||
             to == OpState::Failed;
    case OpState::Completed:
    case OpState::Cancelled:
    case OpState::Failed:
      return to == OpState::Retired;
    case OpState::Retired:
      return false;
  }
  return false;
}

}  // namespace aftershock
