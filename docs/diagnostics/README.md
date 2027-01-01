# JSON errors from C Plek

Run this command from the repository root to reproduce a type error.

```sh
./plekc check examples/type-mismatch.plek --format=json --diagnostics=D2
```

`plekc check` stops at the first error, writes a single JSON object to stderr and exits with status 1. A successful check writes a different object with `ok: true` to stdout. Exit status 2 indicates incorrect usage or a driver failure and can produce plain text.

The [JSON Schema](error.schema.json) uses Draft 2020-12. Its root accepts an error at any level, including arithmetic errors from generated programs. To validate a particular level, use the fragment `#/$defs/D0`, `#/$defs/D1` or `#/$defs/D2` with that schema. Keep the requested level with the invocation. Some D2 errors have exactly the same fields as D1.

The compiler and generated runtime use English for their own explanations and suggestions. Source paths, identifiers and original contract clauses retain their spelling. Tools should match the stable `code` and `error` fields.

For native array and view indexing, a D2 E0204 report can include `index`, `length` and `declaration`. The length belongs to the failing view. The declaration points to the original backing array even when the caller passed a subrange through another function. An empty view has length zero.

## Complete reports

Each link shows the full stderr object, formatted for reading.

| Input and error | D0 | D1 (default) | D2 |
| --- | --- | --- | --- |
| [Adding a u8 to a u16](../../examples/type-mismatch.plek) · E0102 | [Location](examples/type-mismatch-D0.json) | [Types](examples/type-mismatch-D1.json) | [Declarations](examples/type-mismatch-D2.json) |
| [Adding 250 and 10 as u8](../../examples/overflow.plek) · E0201 | [Location](examples/overflow-D0.json) | [Suggestion](examples/overflow-D1.json) | [Exact result](examples/overflow-D2.json) |

## Reading a report

- **D0** always includes `code`, `error`, `file`, `line` and `column`. Use the pair `(code, error)` for decisions. Lines and columns start at 1. Columns count Unicode scalar values. A tab counts as one. A file can be a relative path, an absolute path or a built-in module name.
- **D1** adds `message` and may include `suggestion`. Both are display text and can change or be translated. For `E0102`, `expected` and `received` name the types. For `E0010`, they describe the expected syntax and the token the parser saw.
- **D2** can add `sources`. Each entry points to a declaration in its own file. Match by `operand` (0 or 1). A literal has no declaration, so the first entry can describe operand 1.

For a [contract failure](../contracts.md), the primary location points to the clause keyword. D1 adds the function name in `function` and the original clause in `contract`. D2 identifies a second location with its own `file`, `line` and `column`. Static and runtime failures use the same fields.

| Error | Primary location | Related location at D2 |
| --- | --- | --- |
| `E0401 PRECONDITION_FAILED` | `requires` | `call` points to the function name at the call site |
| `E0402 POSTCONDITION_FAILED` | `ensures` | `return_site` points to the specific `return` that failed |

When D2 includes arithmetic details, `target`, `min` and `max` describe the destination type. The `operator` field uses `=` for a literal or conversion with one operand. Binary operations have two operands. A failed check sets `write_blocked` to true. A numeric overflow includes the exact `result` and `required_bits`. Division or remainder by zero has no result or width.

Check for `operands` before using arithmetic details. The checker can reject an oversized literal before evaluating it or detect a zero divisor even when the dividend is unknown. Use a parser that preserves arbitrary-precision integers. For example, multiplying two maximum `u128` values produces a 256-bit result. Converting JSON numbers through floating point can lose digits.

Ignore unfamiliar fields, including those inside `sources`. For an unknown error, show its location and identifiers along with any available explanation. Keep the original report when forwarding it to another tool.

The current compiler reports a single position. The [source range proposal](source-ranges.md) describes how editors could highlight complete tokens while preserving these coordinates.

## Maintaining the examples

`make test` runs the compiler on both inputs at all three levels and compares the parsed reports with the six files above. The [C Plek validator](../../tests/schema.plek) evaluates the keywords and patterns used by this project's schema. It validates reports at the requested level, including nested locations and exact integer values. [Negative cases](../../tests/diagnostics.plek) remove required fields, change types and values, and check extension fields. The validator rejects unknown schema keywords and patterns. Its scope is the diagnostic schema. It does not implement the complete Draft 2020-12 meta-schema.

After an intentional change to the output, regenerate the examples from the repository root and review the diff.

```sh
make update-diagnostics
git diff -- docs/diagnostics/examples
make test
```
