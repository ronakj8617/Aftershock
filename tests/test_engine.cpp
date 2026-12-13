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
