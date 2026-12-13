# Aftershock: making asynchronous I/O failures reproducible

*Why cancellation/completion races are hard to reproduce, and how to make them
deterministic.*

## The problem

Consider a routine asynchronous read:

1. Thread A submits an async read into a buffer.
2. Thread B requests cancellation.
3. The application, believing the read is done, releases the buffer.
4. The read completes anyway — cancellation is advisory — and the completion
   handler touches freed memory.

This is a use-after-free that depends on the exact interleaving of a
cancellation and a completion. Under stress testing it happens once in ten
thousand runs, and when it does, you get a crash with no explanation. The
question Aftershock answers is:

> Can we systematically discover, reproduce and explain concurrency and
> asynchronous I/O failures that ordinary testing misses?

## The insight: completion is a schedulable event

Most deterministic concurrency testers model **threads, locks and atomics**
(Coyote, Loom, Shuttle, Relacy, GenMC, Nidhugg, `rr`, ThreadSanitizer). Async-I/O
test suites are non-systematic. Aftershock takes a different angle: **the
completion of an asynchronous operation is itself a schedulable event.**

If the scheduler decides *when* a completion, a cancellation and a buffer
release happen, then the race above is no longer a matter of luck. It is a
schedule you can enumerate, replay and explain.

## How it works

**A deterministic scheduler.** Aftershock runs on virtual time. Every event is
ordered by `(time, sequence)` with no wall clock and no real threads, so a
schedule is a pure function of its seed. The same seed produces a byte-identical
trace on any platform — which is what makes a failure reproducible.

**An explicit operation state machine.** Each operation moves through
`Created → Submitted → Running → Cancelling → Completed/Cancelled/Failed →
Retired`. Crucially, `Cancelling` is a distinct, non-terminal state: requesting
cancellation does not mean the operation was cancelled. Completion and
cancellation are modelled as racing events, and the transition table is the
single source of truth for what is legal.

**A verification engine.** Every transition is checked against the table, and
the engine tracks buffer ownership. It detects illegal transitions, double
completion, completion after release, premature release, resource leaks,
never-terminal operations and accounting mismatches. It is explicit about the
boundary: these are invariants *proved* from the modelled event stream, not a
substitute for AddressSanitizer or ThreadSanitizer.

**Backends behind one interface.** A backend decides *when* things happen; the
engine decides what they *mean*. The deterministic simulator and the native
`io_uring` backend implement the same interface, so the same scenario can be run
against both to expose where simulator and kernel semantics diverge.

## Thread interleavings, deterministically

The same idea extends to threads. Aftershock models cooperative threads as C++20
coroutines: each thread suspends at an explicit scheduling point
(`co_await YieldAwaiter`), and an interleaving scheduler picks the next runnable
thread from a seeded RNG. The classic lost-update race falls out immediately:

```
$ aftershock-cli races --seeds 30 --threads 2
explored 30 interleavings of 2 threads; 23 lost an update
first failing seed: 1 (final=1 expected=2)
```

## Minimal reproductions, not just failing seeds

A failing seed is useful; a *minimal* failing schedule is better. Aftershock
records the sequence of scheduling decisions and delta-debugs it, removing
decisions while the failure persists:

```
$ aftershock-cli minimize --seeds 30 --threads 2
full schedule (6 steps): 1 1 0 1 0 0
minimal decision prefix (1): 1
effective schedule (6 steps): 1 0 0 0 1 1
replay final=1 expected=2 (race reproduced)
```

The full six-step interleaving reduces to a single decision: *starting thread 1
first is enough to lose an update.* That is the kind of causal explanation a
stack trace never gives you.

## What it proves, detects, and leaves to other tools

Aftershock is deliberate about this boundary:

- **Proves:** violations of the modelled state machine and resource-lifetime
  rules, from the event stream.
- **Detects via instrumentation:** logical use-after-free and use-after-retire
  indicators based on ownership tracking.
- **Leaves to external tools:** real data races (ThreadSanitizer), real memory
  errors (AddressSanitizer, Valgrind), undefined behaviour (UBSan), and
  exhaustive state-space proofs (model checkers).

## Honest limitations

- The interleaving model is **cooperative**, not preemptive: it explores
  interleavings at explicit scheduling points, not arbitrary machine-code
  interleavings.
- It does not yet apply partial-order reduction, so it enumerates more
  equivalent schedules than necessary.
- The `io_uring` backend is a validated skeleton, not a production integration.

## Related work

Aftershock sits between deterministic concurrency testers (Coyote, Loom,
Shuttle, Relacy, GenMC, Nidhugg, `rr`) and non-systematic async-I/O test suites.
Its contribution is treating I/O completion as a first-class schedulable event
and pairing it with a portable backend abstraction, so the same scenario can be
replayed against a simulator and a real kernel to compare semantics.
