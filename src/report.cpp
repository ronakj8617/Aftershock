#include "aftershock/report.hpp"

#include <sstream>

namespace aftershock {

ExplorationReport Explorer::explore(const ScenarioFn& scenario, std::uint64_t seed_begin,
                                    std::uint64_t seed_end) const {
  ExplorationReport report;
  for (std::uint64_t seed = seed_begin; seed <= seed_end; ++seed) {
    ++report.seeds_explored;
    RunResult result = scenario(seed);
    if (result.failed()) {
      ++report.seeds_failed;
      if (!report.found_failure) {
        report.found_failure = true;
        report.first_failing_seed = seed;
        report.failure = std::move(result);
      }
    }
  }
  return report;
}

FailureReport make_failure_report(const RunResult& result) {
  FailureReport report;
  report.scenario = result.scenario;
  report.seed = result.seed;
  report.full_trace = result.trace.dump();

  VirtualTime first_violation_time = 0;
  bool have_first = false;
  for (const Violation& v : result.verifier.violations()) {
    report.violated_invariants.emplace_back(to_string(v.kind));
    if (!have_first || v.time < first_violation_time) {
      first_violation_time = v.time;
      have_first = true;
    }
  }

  std::ostringstream events;
  for (const TraceEntry& e : result.trace.entries()) {
    if (have_first && e.time > first_violation_time) {
      break;
    }
    events << "[t=" << e.time << "] " << to_string(e.kind);
    if (e.op != kInvalidOperationId) {
      events << " op#" << e.op;
    }
    if (!e.detail.empty()) {
      events << " " << e.detail;
    }
    events << "\n";
  }
  report.relevant_events = events.str();

  std::ostringstream explanation;
  explanation << "Scenario '" << result.scenario << "' failed under seed " << result.seed << ".\n";
  explanation << "Replay with: aftershock-cli replay " << result.scenario << " --seed "
              << result.seed << "\n";
  explanation << "Violated invariants: ";
  for (std::size_t i = 0; i < report.violated_invariants.size(); ++i) {
    if (i != 0) {
      explanation << ", ";
    }
    explanation << report.violated_invariants[i];
  }
  explanation << "\n";
  report.explanation = explanation.str();
  return report;
}

std::string to_string(const FailureReport& report) {
  std::ostringstream os;
  os << "==== Aftershock failure report ====\n";
  os << report.explanation;
  os << "\n-- relevant events (minimal causal prefix) --\n";
  os << report.relevant_events;
  os << "\n-- full trace --\n";
  os << report.full_trace;
  return os.str();
}

}  // namespace aftershock
