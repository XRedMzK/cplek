# Native diagnostics

The stream compiler returns status 1 on a source error and writes a line, column, stable code, error name and English explanation to stderr. It writes no executable bytes on failure. The compiler currently reports the first error per invocation.

```sh
./plekc < examples/type-mismatch.plek > /dev/null
```

The [source range rules](source-ranges.md) use one-based Unicode scalar positions. The end is exclusive and uses the original spelling, including escapes. Tab counts as one scalar. An initial UTF-8 BOM is skipped.

## JSON contract

The native reporter can emit structured diagnostics. The [fixture tool](../../tests/diagnostics.plek) selects a level when rebuilding the compiler. These are the current outputs for [type mismatch](../../examples/type-mismatch.plek) and [overflow](../../examples/overflow.plek).

| Level | Fields | Examples |
| --- | --- | --- |
| D0 | Stable `code`, `error` and location | [Mismatch](examples/type-mismatch-D0.json), [overflow](examples/overflow-D0.json) |
| D1 | Adds a message and applicable expected and received fields | [Mismatch](examples/type-mismatch-D1.json), [overflow](examples/overflow-D1.json) |
| D2 | Can include more context where available | [Mismatch](examples/type-mismatch-D2.json), [overflow](examples/overflow-D2.json) |

For a duplicate name, `previous_declaration` identifies the original binding. For a D2 array or view index failure, `index`, `length` and `declaration` give the attempted index, visible length and original backing declaration. Empty slices have zero length. Runtime errors outside this path can still be code-only. The [schema](error.schema.json) accepts optional fields from previous versions. Consumers should check field presence and use the stable codes for decisions.

## Maintaining the examples

Run `make update-diagnostics`, review the diff and run `make test`. CI checks that the committed examples match the compiler and validates both JSON levels and individual fields.
