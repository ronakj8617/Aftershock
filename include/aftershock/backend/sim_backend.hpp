#pragma once

#include <cstdint>

#include "aftershock/backend/backend.hpp"
#include "aftershock/core/ids.hpp"
#include "aftershock/sim/scheduler.hpp"

namespace aftershock {

/// Latency model for the deterministic simulator.
///
/// Latencies are expressed in virtual nanoseconds. When `adversarial` is true
/// the backend adds a seed-derived jitter to each latency, so that different
/// seeds explore different cancellation/completion orderings.
struct SimBackendConfig {
  VirtualTime start_latency = 100;
  VirtualTime completion_latency = 1000;
  VirtualTime cancel_latency = 500;

  bool adversarial = false;
  VirtualTime start_jitter = 0;
  VirtualTime completion_jitter = 0;
  VirtualTime cancel_jitter = 0;

  /// Probability in [0, 1] that a completion is reported as a failure.
  double failure_probability = 0.0;

  /// Bytes reported for a successful read/write.
  std::int64_t transfer_size = 4096;
};

/// A deterministic, OS-independent asynchronous I/O simulator.
///
/// The simulator schedules `Start`, `Completion` and `CancelTakeEffect` events
/// on the virtual timeline. Because completion is itself a schedulable event,
/// Aftershock can explore cancellation/completion races that ordinary I/O
/// cannot reproduce reliably.
class SimBackend final : public Backend {
 public:
  SimBackend(Scheduler& scheduler, SimBackendConfig config = {});

  const char* name() const override { return "sim"; }

  void submit(Operation& op, CompletionSink& sink) override;
  void request_cancel(Operation& op, CompletionSink& sink) override;
  void retire(Operation& op) override;
  void shutdown() override;

  const SimBackendConfig& config() const { return config_; }
  void set_config(const SimBackendConfig& config) { config_ = config; }

 private:
  VirtualTime jittered(VirtualTime base, VirtualTime jitter);

  Scheduler& scheduler_;
  SimBackendConfig config_;
};

}  // namespace aftershock
