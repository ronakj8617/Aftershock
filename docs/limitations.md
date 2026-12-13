# Limitations

Aftershock is deliberately honest about what it can and cannot do. This
distinction is central to the project.

## What Aftershock proves

Given a schedule, Aftershock can prove that the schedule violates the operation
state machine or the resource-lifetime rules it models:

- illegal state transitions,
- double completion,
- completion after buffer release,
- premature buffer release,
- resource leaks and never-terminal operations,
- completion-accounting mismatches.

These follow directly from the modelled event stream and are not heuristic.

## What Aftershock detects through instrumentation

- Logical use-after-free indicators: a completion referencing a buffer that the
  model has already released.
- Logical use-after-retire: an event referencing an operation the model has
  reclaimed.

These are *indicators* based on the model's ownership tracking, not a substitute
for real memory-error detection.

## What requires external tools

- **Real data races** — use ThreadSanitizer.
- **Real memory errors** (out-of-bounds, genuine use-after-free in native code)
  — use AddressSanitizer or Valgrind.
- **Undefined behaviour** — use UndefinedBehaviorSanitizer.
- **Exhaustive state-space proofs** — use a model checker (GenMC, Nidhugg,
  SPIN, TLA+).

## Simulator vs. kernel semantics

The deterministic simulator is not the kernel. `io_uring` cancellation is
advisory and asynchronous; a completion may still be delivered after a
cancellation is requested. Aftershock treats any divergence between the
simulator and a native backend as a **finding to report**, not as a bug in the
framework. The cross-backend comparison is a first-class goal, not an
afterthought.

## Current scope

- The `io_uring` backend is a validated skeleton: it wires up submission,
  cancellation and completion delivery, but a production integration must supply
  real descriptors and buffers.
- Minimal failing-test-case generation delta-debugs a failing *schedule* down to
  a minimal decision prefix; it does not yet minimise across arbitrary program
  inputs.
- The interleaving model is **cooperative**, not preemptive: threads suspend only
  at explicit scheduling points (`co_await YieldAwaiter`). It explores
  interleavings of those points, not arbitrary instruction-level interleavings of
  machine code.
- Interleaving exploration is sound and exhaustive up to the state abstraction
  (states are memoised, so equivalent schedules are pruned), but it does not yet
  compute explicit persistent sets (dependency-based partial-order reduction).
- Invariants are checked inside the engine rather than through a pluggable
  registry of independent check objects.
