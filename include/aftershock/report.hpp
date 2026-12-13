#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "aftershock/scenarios.hpp"

namespace aftershock {

/// Result of exploring a range of seeds for a scenario.
struct ExplorationReport {
  bool found_failure = false;
  std::uint64_t first_failing_seed = 0;
  std::uint64_t seeds_explored = 0;
  std::uint64_t seeds_failed = 0;
  RunResult failure;  ///< Valid only when found_failure is true.
};

/// Systematically explores schedules by iterating deterministic seeds.
///
/// This is the "adversarial schedule generator" driver: each seed produces a
/// different interleaving of completion and cancellation, and the explorer
/// reports the first seed that exposes a violation.
class Explorer {
 public:
  using ScenarioFn = std::function<RunResult(std::uint64_t)>;

  ExplorationReport explore(const ScenarioFn& scenario, std::uint64_t seed_begin,
                            std::uint64_t seed_end) const;
};

/// A structured, human-readable explanation of a discovered failure.
struct FailureReport {
  std::string scenario;
  std::uint64_t seed = 0;
  std::vector<std::string> violated_invariants;
  std::string explanation;
  std::string relevant_events;  ///< Minimal causal prefix of the trace.
  std::string full_trace;
};

/// Build a failure report from a failing run. The "relevant events" are the
/// trace prefix up to and including the first detected violation, which is the
/// minimal causal sequence needed to explain the failure.
FailureReport make_failure_report(const RunResult& result);

std::string to_string(const FailureReport& report);

}  // namespace aftershock
