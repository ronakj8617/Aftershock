#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "aftershock/backend/sim_backend.hpp"
#include "aftershock/engine.hpp"
#include "aftershock/trace/trace.hpp"
#include "aftershock/verify/verifier.hpp"

namespace aftershock {

/// Outcome of running one scenario.
struct RunResult {
  std::string scenario;
  std::uint64_t seed = 0;
  Trace trace;
  Verifier verifier;

  bool failed() const { return verifier.has_violations(); }
};

namespace detail {

inline Engine::BackendFactory sim_factory(SimBackendConfig config) {
  return [config](Scheduler& scheduler) -> std::unique_ptr<Backend> {
    return std::make_unique<SimBackend>(scheduler, config);
  };
}

inline RunResult finish(const std::string& scenario, std::uint64_t seed, Engine& engine) {
  RunResult result;
  result.scenario = scenario;
  result.seed = seed;
  result.trace = engine.trace();
  result.verifier = engine.verifier();
  return result;
}

}  // namespace detail

/// The canonical cancellation/completion race.
///
/// Timeline (with default latencies):
///   t=0    submit read
///   t=100  start -> Running
///   t=400  cancel requested -> Cancelling
///   t=900  cancel takes effect -> Cancelled, retire scheduled
///   t=950  application releases the buffer (it believes the op is done)
///   t=1000 completion arrives for an already-cancelled op -> late completion
///
/// The late completion touches a buffer that has already been released, which
/// is exactly the use-after-free class of bug Aftershock exists to expose.
inline RunResult run_cancel_race(std::uint64_t seed, bool adversarial = false) {
  SimBackendConfig cfg;
  cfg.adversarial = adversarial;
  cfg.completion_jitter = 400;
  cfg.cancel_jitter = 400;
  EngineConfig ec;
  Engine engine("cancel-race", seed, detail::sim_factory(cfg), ec);
  const BufferId buffer = engine.allocate_buffer();
  const OperationId op = engine.submit(OpKind::Read, buffer);
  engine.request_cancel_at(op, 400);
  engine.release_buffer_at(buffer, 950);
  engine.run();
  engine.shutdown();
  engine.run();
  return detail::finish("cancel-race", seed, engine);
}

/// A "safe" variant: cancellation is slow, so the operation completes normally
/// and the application releases the buffer only afterwards. No violations.
inline RunResult run_completion_first(std::uint64_t seed) {
  SimBackendConfig cfg;
  cfg.cancel_latency = 5000;
  EngineConfig ec;
  Engine engine("completion-first", seed, detail::sim_factory(cfg), ec);
  const BufferId buffer = engine.allocate_buffer();
  const OperationId op = engine.submit(OpKind::Write, buffer);
  engine.request_cancel_at(op, 400);
  engine.release_buffer_at(buffer, 1500);
  engine.run();
  engine.shutdown();
  engine.run();
  return detail::finish("completion-first", seed, engine);
}

/// A deliberately buggy scenario: the application releases the buffer while the
/// operation is still in flight. Aftershock must flag a premature release.
inline RunResult run_premature_release(std::uint64_t seed) {
  SimBackendConfig cfg;
  EngineConfig ec;
  Engine engine("premature-release", seed, detail::sim_factory(cfg), ec);
  const BufferId buffer = engine.allocate_buffer();
  engine.submit(OpKind::Read, buffer);
  engine.release_buffer_at(buffer, 300);  // released before completion at t=1000
  engine.run();
  engine.shutdown();
  engine.run();
  return detail::finish("premature-release", seed, engine);
}

/// A deliberately buggy scenario: an operation is submitted but the engine is
/// shut down before it completes, and its buffer is never released.
inline RunResult run_leak_and_stall(std::uint64_t seed) {
  SimBackendConfig cfg;
  cfg.completion_latency = 100000;  // never completes within the run
  EngineConfig ec;
  Engine engine("leak-and-stall", seed, detail::sim_factory(cfg), ec);
  const BufferId buffer = engine.allocate_buffer();
  engine.submit(OpKind::Read, buffer);
  engine.shutdown_at(500);  // shut down before the operation can complete
  engine.run();
  return detail::finish("leak-and-stall", seed, engine);
}

/// Fault injection under load: a burst of operations with randomised I/O
/// delays, random failures, adversarial cancellation and a shutdown while
/// operations are still active. The exact set of violations depends on the
/// seed, which is exactly what makes the run reproducible.
inline RunResult run_fault_injection(std::uint64_t seed) {
  SimBackendConfig cfg;
  cfg.adversarial = true;
  cfg.completion_jitter = 1500;
  cfg.cancel_jitter = 1500;
  cfg.start_jitter = 200;
  cfg.failure_probability = 0.3;
  EngineConfig ec;
  Engine engine("fault-injection", seed, detail::sim_factory(cfg), ec);

  std::vector<BufferId> buffers;
  std::vector<OperationId> ops;
  for (int i = 0; i < 8; ++i) {
    const BufferId b = engine.allocate_buffer();
    buffers.push_back(b);
    ops.push_back(engine.submit(i % 2 == 0 ? OpKind::Read : OpKind::Write, b));
  }
  for (std::size_t i = 0; i < ops.size(); ++i) {
    if (i % 2 == 0) {
      engine.request_cancel_at(ops[i], 200 + static_cast<VirtualTime>(i) * 10);
    }
  }
  for (const BufferId b : buffers) {
    engine.release_buffer_at(b, 3000);
  }
  engine.shutdown_at(2000);  // shutdown while operations may still be active
  engine.run();
  return detail::finish("fault-injection", seed, engine);
}

/// Many independent operations, each released after its completion. Exercises
/// the per-buffer bookkeeping at scale.
inline RunResult run_many_ops(std::uint64_t seed, int count = 1000) {
  SimBackendConfig cfg;
  EngineConfig ec;
  Engine engine("many-ops", seed, detail::sim_factory(cfg), ec);
  for (int i = 0; i < count; ++i) {
    const BufferId buffer = engine.allocate_buffer();
    engine.submit(OpKind::Read, buffer);
    engine.release_buffer_at(buffer, 5000);
  }
  engine.run();
  engine.shutdown();
  engine.run();
  return detail::finish("many-ops", seed, engine);
}

}  // namespace aftershock
