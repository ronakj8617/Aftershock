#include "aftershock/scenarios.hpp"
#include <gtest/gtest.h>

using namespace aftershock;

namespace {

bool has_violation(const RunResult& result, ViolationKind kind) {
  for (const Violation& v : result.verifier.violations()) {
    if (v.kind == kind) {
      return true;
    }
  }
  return false;
}

}  // namespace

TEST(CancelRace, ReproducesLateCompletion) {
  const RunResult result = run_cancel_race(1);
  EXPECT_TRUE(result.failed());
  EXPECT_TRUE(has_violation(result, ViolationKind::DoubleCompletion));
  EXPECT_TRUE(has_violation(result, ViolationKind::CompletionAfterRelease));
}

TEST(CancelRace, IsDeterministicAcrossRuns) {
  const RunResult a = run_cancel_race(42);
  const RunResult b = run_cancel_race(42);
  EXPECT_EQ(a.trace.dump(), b.trace.dump());
}

TEST(CompletionFirst, PassesCleanly) {
  const RunResult result = run_completion_first(1);
  EXPECT_FALSE(result.failed()) << result.verifier.report();
}

TEST(PrematureRelease, IsDetected) {
  const RunResult result = run_premature_release(1);
  EXPECT_TRUE(result.failed());
  EXPECT_TRUE(has_violation(result, ViolationKind::PrematureRelease));
  // The operation still completes afterwards, touching the released buffer.
  EXPECT_TRUE(has_violation(result, ViolationKind::CompletionAfterRelease));
}

TEST(LeakAndStall, IsDetected) {
  const RunResult result = run_leak_and_stall(1);
  EXPECT_TRUE(result.failed());
  EXPECT_TRUE(has_violation(result, ViolationKind::NeverTerminal));
  EXPECT_TRUE(has_violation(result, ViolationKind::ResourceLeak));
}
