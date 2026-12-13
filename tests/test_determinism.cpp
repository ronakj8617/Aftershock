#include "aftershock/scenarios.hpp"
#include <cstdint>
#include <gtest/gtest.h>
#include <set>
#include <string>

using namespace aftershock;

// The core promise of Aftershock: a failure discovered under one seed can be
// reproduced exactly by replaying that seed.
TEST(Determinism, SameSeedSameTrace) {
  for (std::uint64_t seed : {1u, 7u, 99u, 12345u}) {
    const RunResult a = run_cancel_race(seed, /*adversarial=*/true);
    const RunResult b = run_cancel_race(seed, /*adversarial=*/true);
    EXPECT_EQ(a.trace.dump(), b.trace.dump());
    EXPECT_EQ(a.verifier.count(), b.verifier.count());
  }
}

// Adversarial exploration should reach more than one distinct schedule.
TEST(Determinism, AdversarialSeedsExploreDifferentSchedules) {
  std::set<std::string> traces;
  for (std::uint64_t seed = 1; seed <= 25; ++seed) {
    traces.insert(run_cancel_race(seed, /*adversarial=*/true).trace.dump());
  }
  EXPECT_GT(traces.size(), 1u);
}
