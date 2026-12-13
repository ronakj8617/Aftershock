# Roadmap

Status of the phases defined for the project.

| Phase | Description | Status |
|---|---|---|
| 0 | Prior-art research and technical specification | Design captured in `docs/`; full literature survey is ongoing. |
| 1 | Minimal deterministic simulator | **Done.** Operation model, state machine, scheduler, simulated I/O, cancellation, completion, transition validation. The cancellation/completion race is reproduced reliably. |
| 2 | Adversarial testing | **Done (core).** Seed-driven schedule exploration, fault injection (delays, random failures, adversarial cancellation, shutdown during active operations), resource-lifetime instrumentation, automated invariant checks, and systematic multi-threaded interleaving exploration. |
| 3 | Failure reproduction | **Done (core).** Structured traces, failure reports with a minimal causal prefix, reproducible seeds, and delta-debugging to a minimal reproducing schedule. |
| 4 | Native backend | **In progress.** `io_uring` backend skeleton (Linux + liburing). Cross-backend semantic comparison is next. |
| 5 | Performance engineering | **Started.** Google Benchmark suite for scenario throughput, scheduler throughput and many-operation scaling. Profiling and optimisation pending. |
| 6 | Documentation and release | **In progress.** Architecture, state machine, invariants and limitations documented. |

## Near-term work

1. Cross-backend comparison: run one scenario against `SimBackend` and
   `IoUringBackend` and diff the semantics.
2. Persistent-set / dependency-based partial-order reduction on top of the
   state-memoised explorer (state memoisation is done; explicit persistent sets
   are not).
3. Make invariants pluggable (a registry of check objects that observe engine
   events) instead of living in the engine.
4. Profiling pass with `perf`/Instruments and evidence-backed optimisations.
