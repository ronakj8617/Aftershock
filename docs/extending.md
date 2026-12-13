# Extending Aftershock

The framework is built around a few small interfaces. Adding a new scenario,
backend, invariant or state transition does not require changing the core.

## Adding a scenario

A scenario drives an `Engine`: it allocates buffers, submits operations,
schedules cancellations and releases, then runs and inspects the verifier.

```cpp
#include "aftershock/engine.hpp"
#include "aftershock/backend/sim_backend.hpp"

inline aftershock::RunResult run_my_scenario(std::uint64_t seed) {
  using namespace aftershock;
  SimBackendConfig cfg;
  Engine engine("my-scenario", seed,
                [cfg](Scheduler& s) -> std::unique_ptr<Backend> {
                  return std::make_unique<SimBackend>(s, cfg);
                });
  const BufferId buffer = engine.allocate_buffer();
  const OperationId op = engine.submit(OpKind::Read, buffer);
  engine.request_cancel_at(op, 400);
  engine.release_buffer_at(buffer, 950);
  engine.run();
  engine.shutdown();
  engine.run();
  return /* finish(...) */;
}
```

Register it once and the CLI can list and run it:

```cpp
// in default_scenarios() (registry.hpp)
reg.add({"my-scenario", "one-line description",
         [](std::uint64_t seed, bool adv) { return run_my_scenario(seed); }});
```

No CLI changes are needed: `aftershock-cli list` and `aftershock-cli run` pick
it up automatically.

## Adding a backend

Implement the `Backend` interface and deliver events through the
`CompletionSink`:

```cpp
class MyBackend final : public aftershock::Backend {
 public:
  const char* name() const override { return "my-backend"; }
  void submit(aftershock::Operation& op, aftershock::CompletionSink& sink) override;
  void request_cancel(aftershock::Operation& op, aftershock::CompletionSink& sink) override;
  void retire(aftershock::Operation& op) override;
  void shutdown() override;
};
```

Register it in `default_backends()`:

```cpp
reg.add({"my-backend", [](aftershock::Scheduler& s) -> std::unique_ptr<aftershock::Backend> {
           return std::make_unique<MyBackend>();
         }});
```

Because the engine owns the semantics and the backend owns the timing, the same
scenario runs unchanged against the simulator and a native backend — which is
how cross-backend comparison works.

## Adding an operation state or transition

Edit the transition table in `core/transition.hpp`. It is the single source of
truth: the validator, the verifier and the documentation all derive from it.

## Adding an invariant

Invariants are checked in `Engine` and recorded through `Verifier`. Add a
`ViolationKind` in `verify/invariant.hpp`, a convenience method on `Verifier`,
and the check at the relevant point in the engine.

> Note: making invariants fully pluggable (a registry of independent check
> objects that observe engine events) is a deliberate next step. Today the
> checks live in the engine.

## Adding a concurrency model

The interleaving model lives in `sim/interleaving.hpp` (cooperative threads as
coroutines) and `sim/por.hpp` (the systematic explorer). A new model implements
the same idea: expose scheduling points and let a scheduler choose among
enabled actions.
