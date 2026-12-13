#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "aftershock/backend/backend.hpp"
#include "aftershock/core/operation.hpp"
#include "aftershock/core/resource.hpp"
#include "aftershock/sim/scheduler.hpp"
#include "aftershock/trace/trace.hpp"
#include "aftershock/verify/verifier.hpp"

namespace aftershock {

struct EngineConfig {
  /// Virtual delay between a terminal outcome and retirement of the slot.
  VirtualTime retire_latency = 200;
};

/// The simulation engine: owns the scheduler, a backend, the operation table,
/// the verifier and the trace. It implements `CompletionSink`, so it is the
/// single place where backend events are turned into state-machine transitions
/// and verification checks.
class Engine final : public CompletionSink {
 public:
  using BackendFactory = std::function<std::unique_ptr<Backend>(Scheduler&)>;

  Engine(std::string scenario, std::uint64_t seed, BackendFactory factory,
         EngineConfig config = {});

  // The backend schedules callbacks that hold a reference to this engine (as
  // its CompletionSink). Copying or moving it would leave those references
  // dangling, so both are disabled.
  Engine(const Engine&) = delete;
  Engine& operator=(const Engine&) = delete;
  Engine(Engine&&) = delete;
  Engine& operator=(Engine&&) = delete;

  /// Allocate a tracked buffer. Returns its id.
  BufferId allocate_buffer();

  /// Submit an operation against a buffer. Returns its id.
  OperationId submit(OpKind kind, BufferId buffer);

  /// Request cancellation now.
  void request_cancel(OperationId op);

  /// Release a tracked buffer now.
  void release_buffer(BufferId buffer);

  /// Schedule a cancellation request at an absolute virtual time.
  void request_cancel_at(OperationId op, VirtualTime at);

  /// Schedule a buffer release at an absolute virtual time.
  void release_buffer_at(BufferId buffer, VirtualTime at);

  /// Drain the scheduler.
  void run();

  /// Schedule the shutdown check (never-terminal ops, leaks, accounting) now.
  void shutdown();

  /// Schedule the shutdown check at an absolute virtual time.
  void shutdown_at(VirtualTime at);

  Scheduler& scheduler() { return scheduler_; }
  const Scheduler& scheduler() const { return scheduler_; }
  Backend& backend() { return *backend_; }
  const Trace& trace() const { return trace_; }
  const Verifier& verifier() const { return verifier_; }
  const std::map<OperationId, Operation>& operations() const { return ops_; }
  const std::map<BufferId, BufferRecord>& buffers() const { return buffers_; }

  // CompletionSink
  void on_started(OperationId op) override;
  void on_completion(OperationId op, CompletionInfo info) override;
  void on_cancel_effective(OperationId op) override;

 private:
  void record(EventKind kind, OperationId op, BufferId buffer, std::int64_t payload,
              std::string detail);
  void schedule_retire(OperationId op, VirtualTime at);

  Scheduler scheduler_;
  std::unique_ptr<Backend> backend_;
  EngineConfig config_;
  Trace trace_;
  Verifier verifier_;
  std::map<OperationId, Operation> ops_;
  std::map<BufferId, BufferRecord> buffers_;
  std::map<BufferId, std::vector<OperationId>> ops_by_buffer_;
  OperationId next_op_id_ = 1;
  BufferId next_buffer_id_ = 1;
  EventSeq trace_seq_ = 0;
  std::size_t submitted_count_ = 0;
  std::size_t terminal_count_ = 0;
  bool shutdown_done_ = false;
};

}  // namespace aftershock
