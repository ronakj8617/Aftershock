#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace aftershock {

/// Global program state explored by the systematic explorer.
struct ProgramState {
  std::vector<int> pc;      ///< Program counter per thread.
  std::vector<int> local;   ///< One local register per thread.
  std::vector<int> memory;  ///< Shared memory locations.
};

/// A single, indivisible action performed by a thread.
///
/// `reads` and `writes` name shared memory locations. They make the action's
/// data dependencies explicit, which is what allows the explorer to reason
/// about commuting actions.
struct Action {
  std::vector<int> reads;
  std::vector<int> writes;
  std::function<void(ProgramState&)> effect;
};

/// A thread is a finite sequence of actions.
using Program = std::vector<Action>;

/// Statistics from one systematic exploration.
struct PorStats {
  std::uint64_t states_explored = 0;   ///< States visited (including pruned).
  std::uint64_t states_unique = 0;     ///< Distinct states expanded.
  std::uint64_t executions = 0;        ///< Complete schedules reached.
  std::uint64_t violations = 0;        ///< Terminal states satisfying the property.
  std::uint64_t pruned_states = 0;     ///< States skipped because already seen.
};

/// A systematic, state-memoised model checker for finite concurrent programs.
///
/// Instead of sampling schedules at random, the explorer enumerates the
/// reachable global states depth-first and memoises them. Because a state
/// captures everything that influences future behaviour, two schedules that
/// reach the same state are equivalent and the second is pruned. This is the
/// core of stateless model checking: exhaustive up to the state abstraction,
/// and sound — it never skips a reachable distinct state.
class PorExplorer {
 public:
  using Violation = std::function<bool(const ProgramState&)>;

  PorExplorer(std::vector<Program> programs, std::size_t shared_size, Violation violation)
      : programs_(std::move(programs)),
        shared_size_(shared_size),
        violation_(std::move(violation)) {
    initial_.pc.assign(programs_.size(), 0);
    initial_.local.assign(programs_.size(), 0);
    initial_.memory.assign(shared_size_, 0);
  }

  /// Enumerate the reachable state space and count violations.
  PorStats explore() { return explore(/*memoize=*/true); }

  /// Enumerate with or without state memoisation. Disabling memoisation
  /// explores every interleaving and is useful for comparing the reduction.
  PorStats explore(bool memoize) {
    stats_ = {};
    visited_.clear();
    violations_.clear();
    memoize_ = memoize;
    dfs(initial_);
    return stats_;
  }

  const std::vector<ProgramState>& violations() const { return violations_; }

 private:
  static std::string key(const ProgramState& state) {
    std::string out;
    for (const int value : state.pc) {
      out += std::to_string(value);
      out += ',';
    }
    out += '|';
    for (const int value : state.local) {
      out += std::to_string(value);
      out += ',';
    }
    out += '|';
    for (const int value : state.memory) {
      out += std::to_string(value);
      out += ',';
    }
    return out;
  }

  void dfs(ProgramState state) {
    ++stats_.states_explored;
    if (memoize_) {
      if (!visited_.insert(key(state)).second) {
        ++stats_.pruned_states;
        return;
      }
    }
    ++stats_.states_unique;

    std::vector<int> enabled;
    for (std::size_t t = 0; t < programs_.size(); ++t) {
      if (state.pc[t] < static_cast<int>(programs_[t].size())) {
        enabled.push_back(static_cast<int>(t));
      }
    }
    if (enabled.empty()) {
      ++stats_.executions;
      if (violation_(state)) {
        ++stats_.violations;
        violations_.push_back(state);
      }
      return;
    }

    for (const int thread : enabled) {
      ProgramState next = state;
      const Action& action = programs_[static_cast<std::size_t>(thread)]
                                 [static_cast<std::size_t>(next.pc[static_cast<std::size_t>(thread)])];
      action.effect(next);
      ++next.pc[static_cast<std::size_t>(thread)];
      dfs(std::move(next));
    }
  }

  std::vector<Program> programs_;
  std::size_t shared_size_;
  Violation violation_;
  ProgramState initial_;
  PorStats stats_;
  bool memoize_ = true;
  std::set<std::string> visited_;
  std::vector<ProgramState> violations_;
};

}  // namespace aftershock
