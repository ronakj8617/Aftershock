#include "aftershock/backend/sim_backend.hpp"
#include "aftershock/engine.hpp"
#include <gtest/gtest.h>
#include <memory>

using namespace aftershock;

namespace {

Engine::BackendFactory sim_factory() {
  return [](Scheduler& scheduler) -> std::unique_ptr<Backend> {
    return std::make_unique<SimBackend>(scheduler);
  };
}

bool has_violation(const Verifier& verifier, ViolationKind kind) {
  for (const Violation& v : verifier.violations()) {
    if (v.kind == kind) {
      return true;
    }
  }
  return false;
}

}  // namespace

TEST(Engine, SubmitAgainstUnknownBufferIsFlagged) {
  Engine engine("unknown-buffer", 1, sim_factory());
  engine.submit(OpKind::Read, 999);  // never allocated
  engine.run();
  engine.shutdown();
  engine.run();
  EXPECT_TRUE(has_violation(engine.verifier(), ViolationKind::InvalidBuffer));
}

TEST(Engine, SubmitAgainstReleasedBufferIsFlagged) {
  Engine engine("released-buffer", 1, sim_factory());
  const BufferId buffer = engine.allocate_buffer();
  engine.release_buffer(buffer);
  engine.submit(OpKind::Read, buffer);
  engine.run();
  engine.shutdown();
  engine.run();
  EXPECT_TRUE(has_violation(engine.verifier(), ViolationKind::InvalidBuffer));
}

TEST(Engine, CleanRunHasNoViolations) {
  Engine engine("clean", 1, sim_factory());
  const BufferId buffer = engine.allocate_buffer();
  engine.submit(OpKind::Read, buffer);
  engine.release_buffer_at(buffer, 5000);
  engine.run();
  engine.shutdown();
  engine.run();
  EXPECT_FALSE(engine.verifier().has_violations()) << engine.verifier().report();
}

TEST(Engine, FailedCompletionIsReportedAsFailed) {
  SimBackendConfig cfg;
  cfg.adversarial = true;
  cfg.failure_probability = 1.0;  // every completion fails
  Engine engine("fail-all", 1, [cfg](Scheduler& s) -> std::unique_ptr<Backend> {
    return std::make_unique<SimBackend>(s, cfg);
  });
  const BufferId buffer = engine.allocate_buffer();
  const OperationId op = engine.submit(OpKind::Read, buffer);
  engine.release_buffer_at(buffer, 5000);
  engine.run();
  engine.shutdown();
  engine.run();

  ASSERT_EQ(engine.operations().count(op), 1u);
  bool recorded_as_failed = false;
  bool recorded_as_completed = false;
  for (const TraceEntry& entry : engine.trace().entries()) {
    if (entry.kind == EventKind::Completion && entry.detail == "failed") {
      recorded_as_failed = true;
    }
    if (entry.kind == EventKind::Completion && entry.detail == "completed") {
      recorded_as_completed = true;
    }
  }
  EXPECT_TRUE(recorded_as_failed);
  EXPECT_FALSE(recorded_as_completed);
}

TEST(Engine, ReleasingUnknownBufferIsFlagged) {
  Engine engine("release-unknown", 1, sim_factory());
  engine.release_buffer(999);  // never allocated
  engine.run();
  engine.shutdown();
  engine.run();
  EXPECT_TRUE(has_violation(engine.verifier(), ViolationKind::InvalidBuffer));
}

TEST(Engine, DoubleReleaseIsFlagged) {
  Engine engine("double-release", 1, sim_factory());
  const BufferId buffer = engine.allocate_buffer();
  engine.release_buffer(buffer);
  engine.release_buffer(buffer);
  engine.run();
  engine.shutdown();
  engine.run();
  EXPECT_TRUE(has_violation(engine.verifier(), ViolationKind::InvalidBuffer));
}
