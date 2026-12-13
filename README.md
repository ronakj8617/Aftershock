# Aftershock

**An adversarial testing and verification framework for asynchronous I/O and
concurrency in C++.**

Aftershock systematically explores adverse execution schedules, detects
violations of explicit correctness invariants, and reproduces failures
deterministically from a seed. It targets the class of bugs that ordinary stress
testing almost never reproduces reliably: cancellation/completion races, late
completions against released buffers, double completion, resource leaks and
operations that never reach a terminal state.

## The central idea

Most deterministic concurrency testers (Coyote, Loom, Shuttle, Relacy, GenMC,
Nidhugg, `rr`, ThreadSanitizer) model **threads, locks and atomics**. Async-I/O
test suites are non-systematic. Aftershock treats **the completion of an
asynchronous operation as a first-class schedulable event**, so the races that
matter for I/O — where cancellation and completion interleave — can be explored
systematically and then replayed against a native backend to see where simulator
and kernel semantics diverge.

## What works today

- A deterministic, single-threaded virtual-time scheduler (`Scheduler`).
- An explicit operation state machine with a validated transition table
  (`Created → Submitted → Running → Cancelling → Completed/Cancelled/Failed →
  Retired`).
- A portable, OS-independent I/O simulator (`SimBackend`) that schedules
  `Start`, `Completion` and `CancelTakeEffect` events.
- A verification engine that detects illegal transitions, double completion,
  completion-after-release, premature release, resource leaks, never-terminal
  operations and completion-accounting mismatches.
- Structured traces and reproducible failure reports keyed by seed.
- A seed explorer that finds the first failing schedule.
- Systematic **multi-threaded interleaving exploration** (C++20 coroutines) with
  delta-debugging to a minimal reproducing schedule.
- **State-memoised systematic exploration** of concurrent programs (stateless
  model checking): enumerates reachable states and prunes equivalent schedules.
- **Pluggable registries** for scenarios and backends, so extending the
  framework does not require touching the core.
- A native Linux `io_uring` backend (built when `liburing` is present).

## Build

Requires CMake ≥ 3.24, a C++20 compiler, and Ninja. Tests and benchmarks are
fetched automatically (GoogleTest, Google Benchmark).

```sh
cmake --preset release
cmake --build --preset release
ctest --preset release
```

### Sanitizer presets

```sh
cmake --preset asan   && cmake --build --preset asan   && ctest --test-dir build/asan
cmake --preset ubsan  && cmake --build --preset ubsan  && ctest --test-dir build/ubsan
cmake --preset tsan   && cmake --build --preset tsan   && ctest --test-dir build/tsan
```

These run in CI on Linux. Note: AddressSanitizer can hang at startup on some
macOS/Xcode combinations (a host toolchain issue, unrelated to Aftershock); the
UBSan preset is the reliable local choice on macOS.

## Run

```sh
# List the registered scenarios
./build/release/aftershock-cli list

# Reproduce the canonical cancellation/completion race
./build/release/aftershock-cli run cancel-race --seed 1 --trace

# A "safe" variant where cancellation loses the race
./build/release/aftershock-cli run completion-first --seed 1

# Structured failure report with a minimal causal prefix
./build/release/aftershock-cli report cancel-race --seed 1

# Archive a failing trace to a file (tab-separated, reloadable)
./build/release/aftershock-cli run cancel-race --seed 1 --save-trace race.tsv

# Explore many schedules and report the first failure
./build/release/aftershock-cli explore cancel-race --seeds 50 --adversarial

# Systematically explore thread interleavings for a lost-update race
./build/release/aftershock-cli races --seeds 30 --threads 2

# Delta-debug a failing interleaving down to a minimal reproduction
./build/release/aftershock-cli minimize --seeds 30 --threads 2

# Exhaustively explore the state space with state memoisation
./build/release/aftershock-cli por --threads 3
```

State-memoised exploration collapses equivalent schedules while staying sound:
```
$ aftershock-cli por --threads 3
threads=3
all interleavings: states=5248 executions=1680 violations=1674
state-memoised:    states=175 executions=16 violations=10 pruned=114
```

The interleaving explorer finds the classic lost-update race deterministically:
```
$ aftershock-cli races --seeds 30 --threads 2
explored 30 interleavings of 2 threads; 23 lost an update
first failing seed: 1 (final=1 expected=2)

$ aftershock-cli minimize --seeds 30 --threads 2
full schedule (6 steps): 1 1 0 1 0 0
minimal decision prefix (1): 1
effective schedule (6 steps): 1 0 0 0 1 1
replay final=1 expected=2 (race reproduced)
```

Example output for the race:

```
[t=900 seq=4] CancelTakeEffect op#1 buf#1 cancelled
[t=950 seq=5] Release buf#1 buffer released
[t=1000 seq=6] Completion op#1 buf#1 payload=4096 late completion
2 violation(s):
  [t=1000] DoubleCompletion op#1: completion delivered to operation already in state Cancelled
  [t=1000] CompletionAfterRelease op#1 buf#1: completion arrived after the buffer was released (use-after-free risk)
```

## Documentation

- [`docs/writeup.md`](docs/writeup.md) — the technical narrative: why async I/O
  failures are hard to reproduce and how Aftershock makes them deterministic.
- [`docs/design.md`](docs/design.md) — architecture and components.
- [`docs/extending.md`](docs/extending.md) — how to add a scenario, backend,
  invariant or concurrency model.
- [`docs/state-machine.md`](docs/state-machine.md) — the operation lifecycle.
- [`docs/invariants.md`](docs/invariants.md) — the correctness invariants.
- [`docs/limitations.md`](docs/limitations.md) — what Aftershock proves, detects
  and does **not** cover.
- [`docs/roadmap.md`](docs/roadmap.md) — phases and status.

## Platform support

The core framework and the deterministic simulator build and run on macOS and
Linux. The `io_uring` backend is Linux-only and is enabled automatically when
`liburing` is found.
