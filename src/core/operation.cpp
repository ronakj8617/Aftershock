#include "aftershock/core/operation.hpp"

#include "aftershock/core/transition.hpp"

namespace aftershock {

Operation::Operation(OperationId id, OpKind kind, BufferId buffer, VirtualTime submit_time)
    : id_(id), kind_(kind), buffer_(buffer), submit_time_(submit_time) {}

bool Operation::transition_to(OpState next, VirtualTime time) {
  if (!is_legal_transition(state_, next)) {
    return false;
  }
  state_ = next;
  switch (next) {
    case OpState::Submitted:
      submit_time_ = time;
      break;
    case OpState::Running:
      start_time_ = time;
      break;
    case OpState::Cancelling:
      cancellation_requested_ = true;
      cancel_time_ = time;
      break;
    case OpState::Completed:
    case OpState::Cancelled:
    case OpState::Failed:
      completion_time_ = time;
      break;
    case OpState::Retired:
      retire_time_ = time;
      break;
    case OpState::Created:
      break;
  }
  return true;
}

bool Operation::mark_submitted(VirtualTime time) { return transition_to(OpState::Submitted, time); }

bool Operation::mark_running(VirtualTime time) { return transition_to(OpState::Running, time); }

bool Operation::request_cancel(VirtualTime time) {
  return transition_to(OpState::Cancelling, time);
}

bool Operation::mark_completed(VirtualTime time, CompletionInfo info) {
  completion_ = info;
  return transition_to(OpState::Completed, time);
}

bool Operation::mark_cancelled(VirtualTime time) {
  completion_ = CompletionInfo{0, true, false};
  return transition_to(OpState::Cancelled, time);
}

bool Operation::mark_failed(VirtualTime time, std::int64_t error) {
  completion_ = CompletionInfo{error, false, true};
  return transition_to(OpState::Failed, time);
}

bool Operation::retire(VirtualTime time) { return transition_to(OpState::Retired, time); }

std::string Operation::describe() const {
  std::string out;
  out += "op#";
  out += std::to_string(id_);
  out += " ";
  out += std::string(to_string(kind_));
  out += " buf#";
  out += std::to_string(buffer_);
  out += " state=";
  out += std::string(to_string(state_));
  return out;
}

}  // namespace aftershock
