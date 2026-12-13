#pragma once

#include "aftershock/backend/backend.hpp"

#if defined(AFTERSHOCK_HAS_IO_URING)

#include <memory>

namespace aftershock {

/// Native Linux asynchronous I/O backend built on io_uring.
///
/// This backend is only compiled on Linux when liburing is available. It exists
/// to validate the framework's central claim: that a scenario developed against
/// the deterministic simulator can be replayed against a real kernel backend,
/// exposing where simulator semantics and kernel semantics diverge.
///
/// The skeleton below wires up submission, cancellation and completion
/// delivery. A production integration supplies real file descriptors and
/// buffers; the placeholder here submits against an invalid descriptor so that
/// the completion path (including error completions) is exercised.
class IoUringBackend final : public Backend {
 public:
  IoUringBackend();
  ~IoUringBackend() override;

  IoUringBackend(const IoUringBackend&) = delete;
  IoUringBackend& operator=(const IoUringBackend&) = delete;

  const char* name() const override { return "io_uring"; }

  void submit(Operation& op, CompletionSink& sink) override;
  void request_cancel(Operation& op, CompletionSink& sink) override;
  void retire(Operation& op) override;
  void shutdown() override;

  /// Drain completion queue entries and deliver them to the sink.
  /// When wait_nr > 0, blocks until at least that many completions are ready.
  /// Returns the number of completions processed.
  int poll(CompletionSink& sink, int wait_nr = 0);

 private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

}  // namespace aftershock

#endif  // AFTERSHOCK_HAS_IO_URING
