#include "aftershock/sim/scheduler.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>

using namespace aftershock;

TEST(Scheduler, OrdersByTimeThenSequence) {
  Scheduler sched(1);
  std::vector<int> order;
  sched.schedule_at(30, EventKind::Custom, 0, 0, 0, [&] { order.push_back(3); });
  sched.schedule_at(10, EventKind::Custom, 0, 0, 0, [&] { order.push_back(1); });
  sched.schedule_at(10, EventKind::Custom, 0, 0, 0, [&] { order.push_back(2); });
  sched.schedule_at(20, EventKind::Custom, 0, 0, 0, [&] { order.push_back(4); });
  sched.run_until_idle();

  ASSERT_EQ(order.size(), 4u);
  EXPECT_EQ(order[0], 1);  // t=10, first inserted
  EXPECT_EQ(order[1], 2);  // t=10, second inserted
  EXPECT_EQ(order[2], 4);  // t=20
  EXPECT_EQ(order[3], 3);  // t=30
}

TEST(Scheduler, AdvancesVirtualClock) {
  Scheduler sched(1);
  EXPECT_EQ(sched.now(), 0u);
  sched.schedule_at(500, EventKind::Custom, 0, 0, 0, [] {});
  sched.run_until_idle();
  EXPECT_EQ(sched.now(), 500u);
  EXPECT_TRUE(sched.empty());
}

TEST(Scheduler, NeverMovesTimeBackward) {
  Scheduler sched(1);
  std::vector<VirtualTime> observed;
  sched.set_observer([&observed](const ScheduledTask& task) { observed.push_back(task.time); });

  sched.schedule_at(500, EventKind::Custom, 0, 0, 0, [] {});
  sched.run_until_idle();  // now = 500
  sched.schedule_at(100, EventKind::Custom, 0, 0, 0, [] {});  // scheduled in the past
  sched.run_until_idle();

  ASSERT_EQ(observed.size(), 2u);
  EXPECT_GE(observed[1], observed[0]);  // monotonic
  EXPECT_EQ(observed[1], 500u);         // folded into the present
  EXPECT_GE(sched.now(), 500u);
}

TEST(Rng, DeterministicForSameSeed) {
  Rng a(12345);
  Rng b(12345);
  for (int i = 0; i < 1000; ++i) {
    EXPECT_EQ(a.next_u64(), b.next_u64());
  }
}

TEST(Rng, DifferentSeedsDiverge) {
  Rng a(1);
  Rng b(2);
  EXPECT_NE(a.next_u64(), b.next_u64());
}

TEST(Rng, UniformStaysInRangeAndCovers) {
  Rng rng(12345);
  std::vector<int> counts(6, 0);
  for (int i = 0; i < 60000; ++i) {
    const std::uint64_t value = rng.uniform(6);
    ASSERT_LT(value, 6u);
    ++counts[static_cast<std::size_t>(value)];
  }
  // Each bucket should be within 20% of the 10000 expected draws.
  for (const int count : counts) {
    EXPECT_GT(count, 8000);
    EXPECT_LT(count, 12000);
  }
}

TEST(Rng, UniformZeroIsZero) {
  Rng rng(1);
  EXPECT_EQ(rng.uniform(0), 0u);
}

TEST(Rng, UniformRangeCoversFull64BitRange) {
  Rng rng(12345);
  bool saw_nonzero = false;
  std::uint64_t max_seen = 0;
  for (int i = 0; i < 10000; ++i) {
    const std::uint64_t value = rng.uniform_range(0, UINT64_MAX);
    if (value != 0) {
      saw_nonzero = true;
    }
    if (value > max_seen) {
      max_seen = value;
    }
  }
  EXPECT_TRUE(saw_nonzero);                       // old code returned 0 forever
  EXPECT_GT(max_seen, (std::uint64_t{1} << 63));  // reaches the high half
}

TEST(Rng, UniformRangeIsInclusive) {
  Rng rng(99);
  for (int i = 0; i < 1000; ++i) {
    const std::uint64_t value = rng.uniform_range(10, 12);
    EXPECT_GE(value, 10u);
    EXPECT_LE(value, 12u);
  }
  EXPECT_EQ(rng.uniform_range(7, 7), 7u);
}
