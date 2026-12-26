#include "aftershock/scenarios.hpp"
#include "aftershock/trace/trace.hpp"
#include <cstdio>
#include <gtest/gtest.h>
#include <string>

using namespace aftershock;

TEST(Trace, TsvRoundTrip) {
  const RunResult result = run_cancel_race(1);
  const std::string tsv = result.trace.to_tsv();
  const Trace restored = Trace::from_tsv(tsv);
  EXPECT_EQ(restored.scenario(), result.trace.scenario());
  EXPECT_EQ(restored.seed(), result.trace.seed());
  EXPECT_EQ(restored.size(), result.trace.size());
  EXPECT_EQ(restored.dump(), result.trace.dump());
}

TEST(Trace, SaveAndLoad) {
  const RunResult result = run_cancel_race(1);
  const std::string path = "aftershock_trace_test.tsv";
  ASSERT_TRUE(result.trace.save(path));
  const Trace loaded = Trace::load(path);
  EXPECT_EQ(loaded.dump(), result.trace.dump());
  std::remove(path.c_str());
}

TEST(Trace, LoadMissingFileIsEmpty) {
  const Trace loaded = Trace::load("this_file_does_not_exist.tsv");
  EXPECT_EQ(loaded.size(), 0u);
}

TEST(Trace, TsvEscapesTabsAndNewlines) {
  const std::string tricky = "line1\nline2\ttab\\slash\rcr";
  Trace trace("scenario\twith\nweird", 42);
  trace.record(10, 1, EventKind::Custom, 7, 3, 5, tricky);

  const Trace loaded = Trace::from_tsv(trace.to_tsv());
  EXPECT_EQ(loaded.scenario(), trace.scenario());
  EXPECT_EQ(loaded.seed(), trace.seed());
  ASSERT_EQ(loaded.size(), 1u);
  EXPECT_EQ(loaded.entries()[0].detail, tricky);
}
