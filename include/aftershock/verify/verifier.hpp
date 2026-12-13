#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

#include "aftershock/core/ids.hpp"
#include "aftershock/core/state.hpp"
#include "aftershock/verify/invariant.hpp"

namespace aftershock {

/// A single detected violation, with enough context to explain it.
struct Violation {
  ViolationKind kind = ViolationKind::IllegalTransition;
  VirtualTime time = 0;
  OperationId op = kInvalidOperationId;
  BufferId buffer = kInvalidBufferId;
  std::string detail;
};

/// Collects violations discovered during a run.
class Verifier {
 public:
  void add(ViolationKind kind, VirtualTime time, OperationId op, BufferId buffer,
           std::string detail);

  void illegal_transition(VirtualTime time, OperationId op, OpState from, OpState to);
  void double_completion(VirtualTime time, OperationId op, OpState state);
  void completion_after_release(VirtualTime time, OperationId op, BufferId buffer);
  void premature_release(VirtualTime time, OperationId op, BufferId buffer);
  void resource_leak(VirtualTime time, BufferId buffer);
  void never_terminal(VirtualTime time, OperationId op, OpState state);
  void use_after_retire(VirtualTime time, OperationId op);
  void cancel_after_terminal(VirtualTime time, OperationId op, OpState state);
  void unknown_operation(VirtualTime time, OperationId op, std::string_view context);
  void invalid_buffer(VirtualTime time, OperationId op, BufferId buffer, std::string_view detail);

  bool has_violations() const { return !violations_.empty(); }
  std::size_t count() const { return violations_.size(); }
  const std::vector<Violation>& violations() const { return violations_; }

  /// Human-readable multi-line summary of every violation.
  std::string report() const;

  void clear() { violations_.clear(); }

 private:
  std::vector<Violation> violations_;
};

}  // namespace aftershock
