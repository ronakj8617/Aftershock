#pragma once

#include "aftershock/core/operation.hpp"

namespace aftershock {

/// Receives asynchronous notifications from a backend.
///
/// The backend decides *when* things happen (based on real kernel behaviour or
/// the deterministic simulator); the sink decides what those events *mean* for
/// the operation state machine. Keeping the two separate is what lets the same
/// scenario run against a simulator and a native backend.
class CompletionSink {
 public:
  virtual ~CompletionSink() = default;

  /// The backend has begun executing the operation.
  virtual void on_started(OperationId op) = 0;

  /// The backend reports the operation finished (successfully or not).
  virtual void on_completion(OperationId op, CompletionInfo info) = 0;

  /// A previously requested cancellation has been resolved by the backend.
  virtual void on_cancel_effective(OperationId op) = 0;
};

/// Abstract asynchronous I/O backend.
///
/// Implementations include the deterministic simulator (`SimBackend`) and the
/// native Linux `io_uring` backend. All operating-system specifics live behind
/// this interface so the core framework is portable.
class Backend {
 public:
  virtual ~Backend() = default;

  /// Stable name of the backend, used in reports.
  virtual const char* name() const = 0;

  /// Begin executing an operation. The backend must eventually deliver a
  /// completion (or a cancellation) through the sink.
  virtual void submit(Operation& op, CompletionSink& sink) = 0;

  /// Request cancellation of an in-flight operation.
  virtual void request_cancel(Operation& op, CompletionSink& sink) = 0;

  /// Reclaim an operation that has reached a terminal outcome.
  virtual void retire(Operation& op) = 0;

  /// Release backend resources.
  virtual void shutdown() = 0;
};

}  // namespace aftershock
