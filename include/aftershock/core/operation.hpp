#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "aftershock/core/ids.hpp"
#include "aftershock/core/resource.hpp"
#include "aftershock/core/state.hpp"

namespace aftershock {

/// The kind of asynchronous operation being modelled.
enum class OpKind : std::uint8_t {
  Read,
  Write,
  Custom,
};

constexpr std::string_view to_string(OpKind kind) {
  switch (kind) {
    case OpKind::Read:
      return "Read";
    case OpKind::Write:
      return "Write";
    case OpKind::Custom:
      return "Custom";
  }
  return "Unknown";
}

/// Result delivered when an operation reaches a terminal outcome.
struct CompletionInfo {
  std::int64_t result = 0;  ///< Bytes transferred, or a negative error code.
  bool cancelled = false;   ///< The completion reflects a cancellation.
  bool failed = false;      ///< The completion reflects a failure.
};

/// A single asynchronous operation with an explicit lifecycle.
///
/// Every transition is validated against the state machine in
/// `core/transition.hpp`. Illegal transitions are rejected (the method returns
/// false) so the caller can record a verification violation.
class Operation {
 public:
  Operation(OperationId id, OpKind kind, BufferId buffer, VirtualTime submit_time);

  OperationId id() const { return id_; }
  OpKind kind() const { return kind_; }
  BufferId buffer() const { return buffer_; }
  OpState state() const { return state_; }
  bool cancellation_requested() const { return cancellation_requested_; }
  const CompletionInfo& completion() const { return completion_; }

  std::optional<VirtualTime> submit_time() const { return submit_time_; }
  std::optional<VirtualTime> start_time() const { return start_time_; }
  std::optional<VirtualTime> cancel_time() const { return cancel_time_; }
  std::optional<VirtualTime> completion_time() const { return completion_time_; }
  std::optional<VirtualTime> retire_time() const { return retire_time_; }

  /// Attempt an arbitrary transition. Returns false if it is illegal.
  bool transition_to(OpState next, VirtualTime time);

  bool mark_submitted(VirtualTime time);
  bool mark_running(VirtualTime time);
  bool request_cancel(VirtualTime time);
  bool mark_completed(VirtualTime time, CompletionInfo info);
  bool mark_cancelled(VirtualTime time);
  bool mark_failed(VirtualTime time, std::int64_t error);
  bool retire(VirtualTime time);

  /// Human-readable one-line summary, used in traces and reports.
  std::string describe() const;

 private:
  OperationId id_;
  OpKind kind_;
  BufferId buffer_;
  OpState state_ = OpState::Created;
  bool cancellation_requested_ = false;
  CompletionInfo completion_{};

  std::optional<VirtualTime> submit_time_;
  std::optional<VirtualTime> start_time_;
  std::optional<VirtualTime> cancel_time_;
  std::optional<VirtualTime> completion_time_;
  std::optional<VirtualTime> retire_time_;
};

}  // namespace aftershock
