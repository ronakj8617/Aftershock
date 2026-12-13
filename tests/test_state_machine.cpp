#include "aftershock/core/operation.hpp"
#include "aftershock/core/transition.hpp"
#include <gtest/gtest.h>

using namespace aftershock;

TEST(StateMachine, LegalTransitions) {
  EXPECT_TRUE(is_legal_transition(OpState::Created, OpState::Submitted));
  EXPECT_TRUE(is_legal_transition(OpState::Submitted, OpState::Running));
  EXPECT_TRUE(is_legal_transition(OpState::Submitted, OpState::Cancelling));
  EXPECT_TRUE(is_legal_transition(OpState::Running, OpState::Cancelling));
  EXPECT_TRUE(is_legal_transition(OpState::Cancelling, OpState::Completed));
  EXPECT_TRUE(is_legal_transition(OpState::Cancelling, OpState::Cancelled));
  EXPECT_TRUE(is_legal_transition(OpState::Completed, OpState::Retired));
  EXPECT_TRUE(is_legal_transition(OpState::Cancelled, OpState::Retired));
  EXPECT_TRUE(is_legal_transition(OpState::Failed, OpState::Retired));
}

TEST(StateMachine, IllegalTransitions) {
  EXPECT_FALSE(is_legal_transition(OpState::Retired, OpState::Running));
  EXPECT_FALSE(is_legal_transition(OpState::Completed, OpState::Running));
  EXPECT_FALSE(is_legal_transition(OpState::Cancelled, OpState::Completed));
  EXPECT_FALSE(is_legal_transition(OpState::Created, OpState::Running));
  EXPECT_FALSE(is_legal_transition(OpState::Running, OpState::Submitted));
}

TEST(Operation, LifecycleRecordsTimestamps) {
  Operation op(7, OpKind::Read, 3);
  EXPECT_EQ(op.state(), OpState::Created);
  EXPECT_FALSE(op.submit_time().has_value());  // not submitted yet

  ASSERT_TRUE(op.mark_submitted(10));
  EXPECT_EQ(op.state(), OpState::Submitted);
  ASSERT_TRUE(op.submit_time().has_value());
  EXPECT_EQ(*op.submit_time(), 10u);

  ASSERT_TRUE(op.mark_running(20));
  ASSERT_TRUE(op.request_cancel(30));
  EXPECT_TRUE(op.cancellation_requested());
  EXPECT_EQ(op.state(), OpState::Cancelling);

  ASSERT_TRUE(op.mark_cancelled(40));
  EXPECT_EQ(op.state(), OpState::Cancelled);
  EXPECT_TRUE(op.completion().cancelled);

  ASSERT_TRUE(op.retire(50));
  EXPECT_EQ(op.state(), OpState::Retired);
}

TEST(Operation, RejectsIllegalTransition) {
  Operation op(1, OpKind::Read, 1);
  EXPECT_FALSE(op.mark_running(1));   // Created -> Running is illegal
  EXPECT_FALSE(op.retire(2));         // Created -> Retired is illegal
  EXPECT_EQ(op.state(), OpState::Created);
}
