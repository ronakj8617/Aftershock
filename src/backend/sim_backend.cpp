#include "aftershock/backend/sim_backend.hpp"

#include <utility>

namespace aftershock {

SimBackend::SimBackend(Scheduler& scheduler, SimBackendConfig config)
    : scheduler_(scheduler), config_(config) {}

VirtualTime SimBackend::jittered(VirtualTime base, VirtualTime jitter) {
  if (!config_.adversarial || jitter == 0) {
    return base;
  }
  return base + scheduler_.rng().uniform_range(0, jitter);
}

void SimBackend::submit(Operation& op, CompletionSink& sink) {
  const OperationId id = op.id();
  const VirtualTime t0 = scheduler_.now();
  const VirtualTime start = t0 + jittered(config_.start_latency, config_.start_jitter);
  const VirtualTime complete = t0 + jittered(config_.completion_latency, config_.completion_jitter);

  scheduler_.schedule_at(start, EventKind::Start, id, kInvalidBufferId, 0,
                         [&sink, id] { sink.on_started(id); });

  const std::int64_t transfer_size = config_.transfer_size;
  bool failed = false;
  if (config_.adversarial && config_.failure_probability > 0.0) {
    failed = scheduler_.rng().uniform_real() < config_.failure_probability;
  }
  scheduler_.schedule_at(complete, EventKind::Completion, id, kInvalidBufferId, transfer_size,
                         [&sink, id, failed, transfer_size] {
                           CompletionInfo info;
                           info.failed = failed;
                           info.result = failed ? -5 : transfer_size;
                           sink.on_completion(id, info);
                         });
}

void SimBackend::request_cancel(Operation& op, CompletionSink& sink) {
  const OperationId id = op.id();
  const VirtualTime t0 = scheduler_.now();
  const VirtualTime effect = t0 + jittered(config_.cancel_latency, config_.cancel_jitter);
  scheduler_.schedule_at(effect, EventKind::CancelTakeEffect, id, kInvalidBufferId, 0,
                         [&sink, id] { sink.on_cancel_effective(id); });
}

void SimBackend::retire(Operation& /*op*/) {}

void SimBackend::shutdown() {}

}  // namespace aftershock
