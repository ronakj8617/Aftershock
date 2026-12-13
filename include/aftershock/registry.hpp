#pragma once

#include <functional>
#include <map>
#include <string>
#include <utility>
#include <vector>

#include "aftershock/scenarios.hpp"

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

}  // namespace aftershock
