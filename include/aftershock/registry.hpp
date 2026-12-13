#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "aftershock/backend/backend.hpp"
#include "aftershock/backend/sim_backend.hpp"
#include "aftershock/scenarios.hpp"
#include "aftershock/sim/scheduler.hpp"

#if defined(AFTERSHOCK_HAS_IO_URING)
#include "aftershock/backend/io_uring_backend.hpp"
#endif

namespace aftershock {

/// A named, runnable scenario.
struct ScenarioInfo {
  std::string name;
  std::string description;
  std::function<RunResult(std::uint64_t seed, bool adversarial)> run;
};

/// A registry of scenarios, keyed by name.
///
/// Adding a scenario is a single `add(...)` call; the CLI and any other front
/// end enumerate and dispatch through the registry, so no core code changes.
class ScenarioRegistry {
 public:
  void add(ScenarioInfo info) {
    order_.push_back(info.name);
    scenarios_[info.name] = std::move(info);
  }

  const ScenarioInfo* find(const std::string& name) const {
    auto it = scenarios_.find(name);
    return it == scenarios_.end() ? nullptr : &it->second;
  }

  const std::vector<std::string>& names() const { return order_; }

 private:
  std::vector<std::string> order_;
  std::map<std::string, ScenarioInfo> scenarios_;
};

/// The built-in scenarios, populated once on first use.
inline const ScenarioRegistry& default_scenarios() {
  static const ScenarioRegistry registry = [] {
    ScenarioRegistry reg;
    reg.add({"cancel-race", "cancellation/completion race (expected to fail)",
             [](std::uint64_t seed, bool adversarial) { return run_cancel_race(seed, adversarial); }});
    reg.add({"completion-first", "cancellation loses the race (expected to pass)",
             [](std::uint64_t seed, bool) { return run_completion_first(seed); }});
    reg.add({"premature-release", "buffer released while in flight (expected to fail)",
             [](std::uint64_t seed, bool) { return run_premature_release(seed); }});
    reg.add({"leak-and-stall", "shutdown with a stalled op and leaked buffer",
             [](std::uint64_t seed, bool) { return run_leak_and_stall(seed); }});
    reg.add({"fault-injection", "burst load with delays, failures and shutdown",
             [](std::uint64_t seed, bool) { return run_fault_injection(seed); }});
    reg.add({"many-ops", "many independent operations released after completion",
             [](std::uint64_t seed, bool) { return run_many_ops(seed, 1000); }});
    return reg;
  }();
  return registry;
}

/// A named backend factory.
struct BackendInfo {
  std::string name;
  std::function<std::unique_ptr<Backend>(Scheduler&)> make;
};

/// A registry of backend factories, keyed by name.
///
/// A scenario can be run against any registered backend, which is how the same
/// workload is compared across the deterministic simulator and a native
/// backend. Adding a backend is one `add(...)` call.
class BackendRegistry {
 public:
  void add(BackendInfo info) {
    order_.push_back(info.name);
    backends_[info.name] = std::move(info);
  }

  const BackendInfo* find(const std::string& name) const {
    auto it = backends_.find(name);
    return it == backends_.end() ? nullptr : &it->second;
  }

  const std::vector<std::string>& names() const { return order_; }

 private:
  std::vector<std::string> order_;
  std::map<std::string, BackendInfo> backends_;
};

/// The built-in backends, populated once on first use.
inline const BackendRegistry& default_backends() {
  static const BackendRegistry registry = [] {
    BackendRegistry reg;
    reg.add({"sim", [](Scheduler& scheduler) -> std::unique_ptr<Backend> {
               return std::make_unique<SimBackend>(scheduler);
             }});
#if defined(AFTERSHOCK_HAS_IO_URING)
    reg.add({"io_uring", [](Scheduler&) -> std::unique_ptr<Backend> {
               return std::make_unique<IoUringBackend>();
             }});
#endif
    return reg;
  }();
  return registry;
}

}  // namespace aftershock
