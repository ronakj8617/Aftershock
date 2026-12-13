# Aftershock Design

## 1. Purpose

Aftershock exposes concurrency and asynchronous-I/O failures that ordinary
testing misses, and reproduces them deterministically. It is built around one
thesis:

> The completion of an asynchronous operation is a schedulable event. If the
> scheduler controls *when* completions and cancellations happen, then
> cancellation/completion races and buffer-lifetime violations can be explored
> systematically instead of hoped for.

## 2. Components

### 2.1 Operation model (`core/`)

- `Operation` — a single asynchronous operation: unique id, kind, buffer
  reference, explicit state, cancellation flag, completion info and timestamps
  for every transition.
- `transition.hpp` — the complete transition table; the single source of truth
  for what is legal.
- `resource.hpp` — tracked buffers and their ownership state.

### 2.2 Deterministic scheduler (`sim/`)

- `Scheduler` — a single-threaded virtual-time priority queue ordered by
  `(time, seq)`. There is no wall clock and no real threading, so a schedule is
  a pure function of its seed.
- `Rng` — splitmix64, deterministic across platforms.
- `Event` / `EventKind` — the vocabulary of the schedule.

### 2.3 Backends (`backend/`)

- `Backend` / `CompletionSink` — the abstraction boundary. A backend decides
  *when* things happen; the sink decides what they *mean*.
- `SimBackend` — the deterministic simulator. Latencies are configurable; in
  adversarial mode a seed-derived jitter varies the ordering of cancellation and
  completion.
- `IoUringBackend` — native Linux backend (built when `liburing` is available).

### 2.4 Verification (`verify/`)

- `Verifier` — collects `Violation`s with kind, time, operation, buffer and a
  human-readable detail string.

### 2.5 Trace and reporting (`trace/`, `report.hpp`)

- `Trace` — an ordered record of every event, transition and scheduler decision.
- `FailureReport` — scenario, seed, violated invariants, a minimal causal prefix
  of events, and the full trace.

### 2.6 Engine (`engine.hpp`)

`Engine` owns the scheduler, a backend, the operation table, the verifier and
the trace. It implements `CompletionSink`, so it is the single place where
backend events become state transitions and verification checks. This keeps the
semantics of an operation in one place regardless of which backend produced the
event.

## 3. Execution model

```
scenario ──submit/cancel/release──▶ Engine ──▶ Backend (sim | io_uring)
                                      │              │
                                      │        events (Start/Completion/
                                      │         CancelTakeEffect)
                                      ▼              │
                                 Scheduler ◀─────────┘
                                      │
                              run_until_idle()
                                      │
                       transitions + verification + trace
```

## 4. Determinism

Every source of nondeterminism is removed:

- Virtual time, not wall time.
- A total order on events via `(time, seq)`.
- A seeded PRNG for adversarial jitter and injected failures.

Consequently, the same scenario and seed produce a byte-identical trace on any
platform, which is what makes a discovered failure reproducible.

## 5. Extending

To add a backend, implement `Backend` and deliver events through the
`CompletionSink`. To add a scenario, drive an `Engine` (see
`include/aftershock/scenarios.hpp`). To add an invariant, add a `ViolationKind`
and a check in the engine.
