#include "aftershock/verify/verifier.hpp"

#include <sstream>

namespace aftershock {

void Verifier::add(ViolationKind kind, VirtualTime time, OperationId op, BufferId buffer,
                   std::string detail) {
  violations_.push_back(Violation{kind, time, op, buffer, std::move(detail)});
}

void Verifier::illegal_transition(VirtualTime time, OperationId op, OpState from, OpState to) {
  std::string detail = "illegal transition ";
  detail += std::string(to_string(from));
  detail += " -> ";
  detail += std::string(to_string(to));
  add(ViolationKind::IllegalTransition, time, op, kInvalidBufferId, std::move(detail));
}

void Verifier::double_completion(VirtualTime time, OperationId op, OpState state) {
  std::string detail = "completion delivered to operation already in state ";
  detail += std::string(to_string(state));
  add(ViolationKind::DoubleCompletion, time, op, kInvalidBufferId, std::move(detail));
}

void Verifier::completion_after_release(VirtualTime time, OperationId op, BufferId buffer) {
  add(ViolationKind::CompletionAfterRelease, time, op, buffer,
      "completion arrived after the buffer was released (use-after-free risk)");
}

void Verifier::premature_release(VirtualTime time, OperationId op, BufferId buffer) {
  add(ViolationKind::PrematureRelease, time, op, buffer,
      "buffer released while the operation could still complete");
}

void Verifier::resource_leak(VirtualTime time, BufferId buffer) {
  add(ViolationKind::ResourceLeak, time, kInvalidOperationId, buffer,
      "buffer allocated but never released at shutdown");
}

void Verifier::never_terminal(VirtualTime time, OperationId op, OpState state) {
  std::string detail = "operation never reached a terminal outcome (state ";
  detail += std::string(to_string(state));
  detail += ")";
  add(ViolationKind::NeverTerminal, time, op, kInvalidBufferId, std::move(detail));
}

void Verifier::use_after_retire(VirtualTime time, OperationId op) {
  add(ViolationKind::UseAfterRetire, time, op, kInvalidBufferId,
      "event referenced an operation that was already retired");
}

void Verifier::cancel_after_terminal(VirtualTime time, OperationId op, OpState state) {
  std::string detail = "cancellation requested after terminal outcome ";
  detail += std::string(to_string(state));
  add(ViolationKind::CancelAfterTerminal, time, op, kInvalidBufferId, std::move(detail));
}

void Verifier::unknown_operation(VirtualTime time, OperationId op, std::string_view context) {
  std::string detail = "event referenced an unknown operation during ";
  detail += context;
  add(ViolationKind::UnknownOperation, time, op, kInvalidBufferId, std::move(detail));
}

void Verifier::invalid_buffer(VirtualTime time, OperationId op, BufferId buffer,
                              std::string_view detail) {
  add(ViolationKind::InvalidBuffer, time, op, buffer, std::string(detail));
}

std::string Verifier::report() const {
  std::ostringstream os;
  os << violations_.size() << " violation(s):\n";
  for (const Violation& v : violations_) {
    os << "  [t=" << v.time << "] " << to_string(v.kind) << " op#" << v.op;
    if (v.buffer != kInvalidBufferId) {
      os << " buf#" << v.buffer;
    }
    os << ": " << v.detail << "\n";
  }
  return os.str();
}

}  // namespace aftershock
