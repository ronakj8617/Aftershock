# Operation State Machine

## States

| State | Meaning |
|---|---|
| `Created` | Constructed but not submitted. |
| `Submitted` | Handed to the backend. |
| `Running` | The backend has begun executing the operation. |
| `Cancelling` | Cancellation has been requested but not yet resolved. |
| `Completed` | Finished successfully (terminal outcome). |
| `Cancelled` | Cancellation won the race (terminal outcome). |
| `Failed` | Finished with an error (terminal outcome). |
| `Retired` | Fully reclaimed; no further transitions are legal. |

Requesting cancellation does **not** mean the operation has been cancelled.
`Cancelling` is a distinct, non-terminal state precisely so that completion and
cancellation can race.

## Transition table

```
Created     -> Submitted | Failed
Submitted   -> Running | Cancelling | Completed | Cancelled | Failed
Running     -> Cancelling | Completed | Cancelled | Failed
Cancelling  -> Completed | Cancelled | Failed
Completed   -> Retired
Cancelled   -> Retired
Failed      -> Retired
Retired     -> (none)
```

## Diagram

```
                 +---------+
                 | Created |
                 +----+----+
                      | submit
                      v
                 +----------+   cancel    +------------+
                 | Submitted+------------>| Cancelling |
                 +----+-----+             +-----+------+
                      | start                   |
                      v                         | cancel wins
                 +---------+   cancel          v
                 | Running +---------------->+-----------+
                 +----+----+                 | Cancelled |
                      |                       +-----+-----+
                      | completion                  |
                      v                             |
                 +-----------+                      |
                 | Completed |                      |
                 +-----+-----+                      |
                       |                            |
                       | retire                     | retire
                       v                            v
                 +-------------------------------------+
                 |              Retired                |
                 +-------------------------------------+
```

A completion that arrives while in `Cancelling` resolves to `Completed`
(completion won). A cancellation resolution that arrives while in `Cancelling`
resolves to `Cancelled` (cancellation won). A completion that arrives after the
operation is already terminal is a **late completion** and is reported.
