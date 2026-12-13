#include <benchmark/benchmark.h>

#include "aftershock/scenarios.hpp"
#include "aftershock/sim/scheduler.hpp"

using namespace aftershock;

// Throughput of a full scenario run (submit, cancel, race, verify, trace).
static void BM_CancelRace(benchmark::State& state) {
  for (auto _ : state) {
    const RunResult result = run_cancel_race(1);
    benchmark::DoNotOptimize(result.verifier.count());
  }
  state.SetItemsProcessed(state.iterations());
}
BENCHMARK(BM_CancelRace);

// Raw scheduler throughput: how many virtual events per second can be ordered.
static void BM_SchedulerThroughput(benchmark::State& state) {
  const auto events = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    Scheduler sched(1);
    std::uint64_t sink = 0;
    for (std::size_t i = 0; i < events; ++i) {
      sched.schedule_at(static_cast<VirtualTime>(i % 64), EventKind::Custom, 0, 0, 0,
                        [&sink] { ++sink; });
    }
    sched.run_until_idle();
    benchmark::DoNotOptimize(sink);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(events));
}
BENCHMARK(BM_SchedulerThroughput)->Arg(1000)->Arg(10000)->Arg(100000);

// Same workload, but with the queue capacity reserved up front.
static void BM_SchedulerThroughputReserved(benchmark::State& state) {
  const auto events = static_cast<std::size_t>(state.range(0));
  for (auto _ : state) {
    Scheduler sched(1);
    sched.reserve(events);
    std::uint64_t sink = 0;
    for (std::size_t i = 0; i < events; ++i) {
      sched.schedule_at(static_cast<VirtualTime>(i % 64), EventKind::Custom, 0, 0, 0,
                        [&sink] { ++sink; });
    }
    sched.run_until_idle();
    benchmark::DoNotOptimize(sink);
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(events));
}
BENCHMARK(BM_SchedulerThroughputReserved)->Arg(1000)->Arg(10000)->Arg(100000);

// End-to-end throughput of many independent operations, each released after
// completion. Exercises the per-buffer bookkeeping at scale.
static void BM_ManyOps(benchmark::State& state) {
  const auto count = static_cast<int>(state.range(0));
  for (auto _ : state) {
    const RunResult result = run_many_ops(1, count);
    benchmark::DoNotOptimize(result.verifier.count());
  }
  state.SetItemsProcessed(state.iterations() * static_cast<std::int64_t>(count));
}
BENCHMARK(BM_ManyOps)->Arg(100)->Arg(1000)->Arg(10000);

BENCHMARK_MAIN();
