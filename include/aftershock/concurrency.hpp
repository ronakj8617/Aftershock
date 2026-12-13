#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

#include "aftershock/sim/interleaving.hpp"
#include "aftershock/sim/por.hpp"

namespace aftershock {

/// A shared, non-atomic counter — the classic lost-update target.
struct SharedCounter {
  int value = 0;
};

/// A cooperative thread that increments `counter` in three steps: read,
/// compute, write. Interleaving the read/compute/write of two threads loses an
/// update, exactly as a missing lock does in real code.
inline Task increment_task(SharedCounter& counter) {
  const int local = counter.value;  // read
  co_await YieldAwaiter{};          // scheduling point
  const int updated = local + 1;    // compute
  co_await YieldAwaiter{};          // scheduling point
  counter.value = updated;          // write
}

/// Result of one interleaving of the lost-update workload.
struct RaceResult {
  std::uint64_t seed = 0;
  int threads = 0;
  int final_value = 0;
  int expected = 0;
  std::size_t steps = 0;
  std::vector<int> schedule;

  bool race_found() const { return final_value != expected; }
};

/// Run the lost-update workload under a single interleaving.
inline RaceResult run_lost_update(std::uint64_t seed, int threads = 2) {
  SharedCounter counter;
  InterleavingScheduler scheduler(seed);
  for (int i = 0; i < threads; ++i) {
    scheduler.spawn(increment_task(counter));
  }
  scheduler.run();

  RaceResult result;
  result.seed = seed;
  result.threads = threads;
  result.final_value = counter.value;
  result.expected = threads;
  result.steps = scheduler.steps();
  result.schedule = scheduler.schedule();
  return result;
}

/// Replay a fixed schedule of thread choices.
inline RaceResult run_lost_update_schedule(const std::vector<int>& schedule, int threads = 2) {
  SharedCounter counter;
  InterleavingScheduler scheduler(0);
  for (int i = 0; i < threads; ++i) {
    scheduler.spawn(increment_task(counter));
  }
  scheduler.run_with_schedule(schedule);

  RaceResult result;
  result.threads = threads;
  result.final_value = counter.value;
  result.expected = threads;
  result.steps = scheduler.steps();
  result.schedule = scheduler.schedule();
  return result;
}

/// Delta-debug a failing schedule down to a minimal decision prefix that still
/// loses an update. Each step removes one scheduling decision and keeps the
/// removal only if the race still occurs; the remaining steps are then
/// scheduled in a deterministic default order. This isolates the scheduling
/// decision(s) causally responsible for the race, rather than only reporting a
/// failing seed.
inline std::vector<int> minimize_schedule(std::vector<int> schedule, int threads = 2) {
  bool changed = true;
  while (changed) {
    changed = false;
    for (std::size_t i = 0; i < schedule.size(); ++i) {
      std::vector<int> candidate = schedule;
      candidate.erase(candidate.begin() + static_cast<std::ptrdiff_t>(i));
      if (run_lost_update_schedule(candidate, threads).race_found()) {
        schedule = std::move(candidate);
        changed = true;
        break;
      }
    }
  }
  return schedule;
}

/// A simple cooperative lock, used to demonstrate the fixed version.
struct CooperativeLock {
  bool held = false;
};

inline Task increment_locked_task(SharedCounter& counter, CooperativeLock& lock) {
  while (lock.held) {
    co_await YieldAwaiter{};
  }
  lock.held = true;
  const int local = counter.value;
  co_await YieldAwaiter{};
  const int updated = local + 1;
  co_await YieldAwaiter{};
  counter.value = updated;
  lock.held = false;
}

/// Run the same workload with a critical section. No update is ever lost.
inline RaceResult run_lost_update_locked(std::uint64_t seed, int threads = 2) {
  SharedCounter counter;
  CooperativeLock lock;
  InterleavingScheduler scheduler(seed);
  for (int i = 0; i < threads; ++i) {
    scheduler.spawn(increment_locked_task(counter, lock));
  }
  scheduler.run();

  RaceResult result;
  result.seed = seed;
  result.threads = threads;
  result.final_value = counter.value;
  result.expected = threads;
  result.steps = scheduler.steps();
  result.schedule = scheduler.schedule();
  return result;
}

/// Summary of exploring many interleavings for the lost-update race.
struct RaceExploration {
  bool found = false;
  std::uint64_t first_failing_seed = 0;
  std::uint64_t explored = 0;
  std::uint64_t failed = 0;
  RaceResult example;
};

inline RaceExploration explore_lost_update(std::uint64_t seed_begin, std::uint64_t seed_end,
                                           int threads = 2) {
  RaceExploration report;
  for (std::uint64_t seed = seed_begin; seed <= seed_end; ++seed) {
    ++report.explored;
    const RaceResult result = run_lost_update(seed, threads);
    if (result.race_found()) {
      ++report.failed;
      if (!report.found) {
        report.found = true;
        report.first_failing_seed = seed;
        report.example = result;
      }
    }
  }
  return report;
}

/// The lost-update workload expressed as an explicit action program, for the
/// systematic (state-memoised) explorer. Each thread reads the shared counter,
/// increments a local register, then writes it back.
inline Program lost_update_program(int thread_index) {
  const std::size_t self = static_cast<std::size_t>(thread_index);
  Program program;
  program.push_back(Action{{0}, {}, [self](ProgramState& s) { s.local[self] = s.memory[0]; }});
  program.push_back(Action{{}, {}, [self](ProgramState& s) { s.local[self] += 1; }});
  program.push_back(Action{{}, {0}, [self](ProgramState& s) { s.memory[0] = s.local[self]; }});
  return program;
}

/// Systematically explore every reachable state of the lost-update workload.
/// With memoisation enabled the search prunes equivalent schedules; disabling it
/// enumerates every interleaving, which makes the reduction measurable.
inline PorStats explore_lost_update_systematic(int threads = 2, bool memoize = true) {
  std::vector<Program> programs;
  for (int i = 0; i < threads; ++i) {
    programs.push_back(lost_update_program(i));
  }
  PorExplorer explorer(std::move(programs), 1,
                       [threads](const ProgramState& s) { return s.memory[0] != threads; });
  return explorer.explore(memoize);
}

}  // namespace aftershock
