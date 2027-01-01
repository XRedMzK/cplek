# High-Level Stability, Low-Level Evolution

[Русский](stability.ru.md)

*Stable Above. Evolving Below.*

**Change the high-level interface last. The implementation can change every day.** Start at the lowest layer that can solve the problem while preserving the guarantees callers rely on.

## Stability hierarchy

| Layer | Change policy |
| --- | --- |
| Public API | Give existing callers the strongest protection. Change the interface only as a last resort. |
| High-level libraries | Add capabilities while keeping existing client code compatible. |
| Abstractions and types | Review changes to type rules and invariants and check their impact on users. |
| Runtime | Rework resource management and execution regularly within the published guarantees. |
| Backend | Change how operations map to a target freely while preserving their semantics. |
| Machine code and optimizer | Experiment continuously. Verify equivalence and keep [optimizations open to inspection](optimization.md). |

## One call, different implementations

This sketch illustrates a possible model API. The current language does not provide `Model` or this method syntax.

```text
let model: Model = Model()
model.run()
```

The library can replace its allocator, rewrite the compute engine, add SIMD or move work from a CPU to a GPU. Even a complete internal redesign should leave those two lines unchanged.

Suppose `run()` promises that callers can reuse the input buffer when it returns. A GPU implementation that returns while the device is still reading the buffer breaks that promise. It must finish reading or take its own copy before returning. A contract test can reuse the buffer immediately and check that the computation still uses the original input.

## A testable contract for every high-level interface

Document each guarantee and how to verify it. Run the same checks against the current implementation and its replacement.

| Contract | What to specify and check |
| --- | --- |
| Behavior | Results, observable side effects and their order. For numerical results, specify exact equality or an explicit tolerance. |
| Input and output types | Accepted types, shapes, ranges and return types. Include boundary cases and rejected inputs. |
| Errors | Which failures callers can observe, how they are reported and what state remains after a failure. |
| Memory | Who owns each buffer, how long references remain valid and when storage can be reused or released. |
| Thread safety | If concurrent use is promised, state which calls may overlap and test them together. |
| Compatibility | Which client versions and forms of compatibility are supported. Run existing clients unchanged and check any promised binary or data format compatibility. |

C Plek's [`requires` and `ensures`](contracts.md) express some conditions on arguments and results. Other guarantees need documentation and checks of their own. If a replacement changes a guarantee, treat it as an interface change and explain the impact on callers.

## An example in the repository

The [stream program](../tests/programs/streams.plek) calls `combine(next(), next())`. Each call to `next()` increments the same counter. Left-to-right evaluation produces `12` on the first iteration. Evaluating the right argument first would produce `21`.

The [backend tests](../tests/backend.plek) run that source through the C and direct ELF backends. Both must produce the expected numbers, echo all 256 byte values, write `!` to stderr and exit with status `7`. Run `make test-full` to check those guarantees.
