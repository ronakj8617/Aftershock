#include "aftershock/registry.hpp"
#include "aftershock/report.hpp"
#include "aftershock/scenarios.hpp"
#include <gtest/gtest.h>
#include <string>

using namespace aftershock;

TEST(Explorer, FindsFirstFailingSeed) {
  Explorer explorer;
  const ExplorationReport report =
      explorer.explore([](std::uint64_t seed) { return run_cancel_race(seed); }, 1, 10);
  EXPECT_TRUE(report.found_failure);
  EXPECT_EQ(report.first_failing_seed, 1u);
  EXPECT_EQ(report.seeds_explored, 10u);
  EXPECT_GT(report.seeds_failed, 0u);
}

TEST(Explorer, ReportsNoFailureForSafeScenario) {
  Explorer explorer;
  const ExplorationReport report =
      explorer.explore([](std::uint64_t seed) { return run_completion_first(seed); }, 1, 10);
  EXPECT_FALSE(report.found_failure);
  EXPECT_EQ(report.seeds_failed, 0u);
}

TEST(FailureReport, ContainsSeedAndInvariants) {
  const RunResult result = run_cancel_race(1);
  ASSERT_TRUE(result.failed());
  const FailureReport report = make_failure_report(result);
  EXPECT_EQ(report.seed, 1u);
  EXPECT_FALSE(report.violated_invariants.empty());
  const std::string text = to_string(report);
  EXPECT_NE(text.find("seed 1"), std::string::npos);
  EXPECT_NE(text.find("DoubleCompletion"), std::string::npos);
  EXPECT_NE(text.find("relevant events"), std::string::npos);
}

TEST(Registry, ListsBuiltinScenarios) {
  const ScenarioRegistry& registry = default_scenarios();
  EXPECT_NE(registry.find("cancel-race"), nullptr);
  EXPECT_NE(registry.find("fault-injection"), nullptr);
  EXPECT_EQ(registry.find("does-not-exist"), nullptr);
  EXPECT_GE(registry.names().size(), 5u);
}

TEST(Registry, RegisteredScenarioRuns) {
  const ScenarioInfo* info = default_scenarios().find("cancel-race");
  ASSERT_NE(info, nullptr);
  const RunResult result = info->run(1, false);
  EXPECT_TRUE(result.failed());
}

TEST(Registry, ListsBuiltinBackends) {
  const BackendRegistry& registry = default_backends();
  EXPECT_NE(registry.find("sim"), nullptr);
  EXPECT_EQ(registry.find("does-not-exist"), nullptr);
  EXPECT_GE(registry.names().size(), 1u);
}
