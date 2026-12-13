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
