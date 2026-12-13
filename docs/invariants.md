# Correctness Invariants

Aftershock checks the following invariants against the modelled event stream.
Each maps to a `ViolationKind` in `include/aftershock/verify/invariant.hpp`.

| Invariant | Kind | Description |
|---|---|---|
| Legal transitions only | `IllegalTransition` | Every state change must appear in the transition table. |
| No double completion | `DoubleCompletion` | A completion delivered to an already-terminal operation. |
| No completion after release | `CompletionAfterRelease` | A completion arrived after its buffer was released (use-after-free risk). |
| No premature release | `PrematureRelease` | A buffer released while its operation could still complete. |
| No resource leaks | `ResourceLeak` | A buffer allocated but never released at shutdown. |
| No stalled operations | `NeverTerminal` | An operation that never reached a terminal outcome. |
| Completion accounting | `CompletionAccounting` | The number of terminal outcomes must match the number of submissions at shutdown. |
| No use after retire | `UseAfterRetire` | A `Start`/`Completion` event referenced an already-retired operation. |
| No cancel after terminal | `CancelAfterTerminal` | Cancellation requested after a terminal outcome. |

## What "verified" means here

These invariants are checked against the **modelled** event stream — the sequence
of submissions, cancellations, completions and releases that the scheduler
produced. Aftershock can therefore *prove* that a given schedule violates the
operation state machine or the resource-lifetime rules it models.

It does **not** prove the absence of real C++ data races or memory errors. Those
require instrumentation (AddressSanitizer, ThreadSanitizer, Valgrind) or a
model checker. See [`limitations.md`](limitations.md).
