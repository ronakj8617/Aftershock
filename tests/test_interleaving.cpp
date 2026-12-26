#include "aftershock/concurrency.hpp"
#include <gtest/gtest.h>
#include <set>

using namespace aftershock;

TEST(Interleaving, LostUpdateRaceIsFound) {
  const RaceExploration report = explore_lost_update(1, 50, 2);
  EXPECT_TRUE(report.found);
  EXPECT_GT(report.failed, 0u);
  EXPECT_LT(report.example.final_value, report.example.expected);
}

TEST(Interleaving, DeterministicForSameSeed) {
  const RaceResult a = run_lost_update(7, 2);
  const RaceResult b = run_lost_update(7, 2);
  EXPECT_EQ(a.final_value, b.final_value);
  EXPECT_EQ(a.steps, b.steps);
}

TEST(Interleaving, ExploresMultipleOutcomes) {
  std::set<int> outcomes;
  for (std::uint64_t seed = 1; seed <= 50; ++seed) {
    outcomes.insert(run_lost_update(seed, 2).final_value);
  }
  EXPECT_GT(outcomes.size(), 1u);  // both correct and lost-update outcomes occur
}

TEST(Interleaving, LockPreventsLostUpdate) {
  for (std::uint64_t seed = 1; seed <= 200; ++seed) {
    const RaceResult result = run_lost_update_locked(seed, 2);
    EXPECT_FALSE(result.race_found()) << "seed " << seed;
  }
}

TEST(Interleaving, MoreThreadsLoseMoreUpdates) {
  const RaceResult result = run_lost_update(3, 4);
  EXPECT_LE(result.final_value, result.expected);
}

TEST(Interleaving, MinimizesFailingSchedule) {
  const RaceExploration report = explore_lost_update(1, 50, 2);
  ASSERT_TRUE(report.found);
  const std::vector<int> minimal = minimize_schedule(report.example.schedule, 2);
  EXPECT_LE(minimal.size(), report.example.schedule.size());
  // The minimized schedule must still reproduce the race.
  EXPECT_TRUE(run_lost_update_schedule(minimal, 2).race_found());
}

TEST(Por, FindsLostUpdateSystematically) {
  const PorStats stats = explore_lost_update_systematic(2);
  EXPECT_GT(stats.violations, 0u);
}

TEST(Por, MemoizationReducesExploration) {
  const PorStats full = explore_lost_update_systematic(2, /*memoize=*/false);
  const PorStats reduced = explore_lost_update_systematic(2, /*memoize=*/true);
  EXPECT_LT(reduced.states_unique, full.states_unique);
  EXPECT_GT(reduced.pruned_states, 0u);
  EXPECT_GT(reduced.violations, 0u);  // memoisation does not hide the race
}

TEST(Por, IsDeterministic) {
  const PorStats a = explore_lost_update_systematic(3);
  const PorStats b = explore_lost_update_systematic(3);
  EXPECT_EQ(a.states_unique, b.states_unique);
  EXPECT_EQ(a.violations, b.violations);
}

TEST(Por, ExploresLargerPrograms) {
  const PorStats stats = explore_lost_update_systematic(4);
  EXPECT_GT(stats.violations, 0u);
  EXPECT_GT(stats.states_unique, 0u);
}

namespace {
Task spin_forever() {
  while (true) {
    co_await YieldAwaiter{};
  }
}
}  // namespace

TEST(Interleaving, StepBudgetStopsNonTerminatingThreads) {
  InterleavingScheduler scheduler(1);
  scheduler.set_max_steps(1000);
  scheduler.spawn(spin_forever());
  scheduler.run();
  EXPECT_TRUE(scheduler.budget_exhausted());
  EXPECT_EQ(scheduler.steps(), 1000u);
}
