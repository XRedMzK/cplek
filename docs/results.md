# Checked results

A function returning `T or E` either succeeds with a `T` or fails with an `E`. This is a checked two-alternative [tagged union](unions.md). It can represent a valid negative value, zero or any other success without reserving a sentinel. Run [the complete division example](../examples/results.plek) with `./plekc run examples/results.plek`.

```c
enum DivisionError { Zero, Overflow }

fn divide(a: i32, b: i32) -> i32 or DivisionError
    ensures b != 0 || is_variant(result, Err)
{
    if b == 0 { return Err(DivisionError.Zero) }
    if a == -2147483648 && b == -1 { return Err(DivisionError.Overflow) }
    return Ok(a / b)
}

fn show(a: i32, b: i32) {
    switch divide(a, b) {
        case Ok(n) { print(n) }
        case Err(reason) { print(reason) }
    }
}
```

## Producing a result

`return Ok(expression)` and `return Err(expression)` type-check the payload against the corresponding type. Each expression runs once. Both types can be the same, as in `i32 or i32`. The tag still distinguishes them. A scalar, enum, record or named union can be a payload. Both success and failure are ordinary control flow. A caller can continue after handling a failure.

`return divide(a, b)` forwards both alternatives to a caller with exactly the same ordered pair of types. This also works across modules. The keywords `or`, `Ok` and `Err` are contextual. The constructors have special meaning at the start of a checked return. No implicit success wrapping occurs.

## Handling a result

Switch immediately or store a result in an immutable local with `let answer = divide(a, b)`. An annotation such as `let answer: i32 or DivisionError = divide(a, b)` verifies the pair explicitly. Binding another name to the result transfers the obligation to the new binding. A result can be inspected again after handling. It cannot be overwritten, borrowed, used as an ordinary payload or silently dropped. The pair syntax is available on native return types and local annotations. To store alternatives in arrays or pass them to parameters, define a named union.

- Each `switch` must cover `Ok` and `Err`. A binding is an immutable copy confined to that arm. Use `(_)` to explicitly ignore a payload in a specific arm. A catch-all `default` cannot replace either decision.
- Check every path leaving the local scope, including `return`, `break` and `continue`. A switch in only one branch of an `if` leaves work outstanding in the other. The compiler joins paths conservatively, without proving correlations between conditions. A `for` or `while` body may run zero times. A `do` body always runs.
- A postcondition can inspect the tag using `is_variant(result, Ok)` or `is_variant(result, Err)`. A tag test in ordinary code cannot discharge the obligation to handle both alternatives.

These checks require an explicit decision at each exit. They cannot establish whether the response to an error is appropriate. For example, `case Err(_) {}` deliberately ignores a failure. Review that arm as a policy choice.

## Input without sentinel values

The [checked input module](input.md) returns `i32 or ParseError` for bytes, strings, scalar slices and physical lines. A valid `-1`, an invalid digit, overflow and end of file all have distinct outcomes.

## Review and diagnostics

The [API snapshot](api.md) includes both payload types in the signature. JSON supplies `outcome.must_handle` and `outcome.layout` with tags, offsets, types and sizes. The [native tests](../tests/outcomes.plek) cover nested payloads, identical types, forwarding, branch joins, loop transfers and cross-file locations.

[Diagnostic E0140](diagnostics/README.md#checked-results) identifies an unhandled result. An incomplete switch uses E0135 and lists the missing alternatives. A type mismatch uses E0102 and preserves both type names in a pair.
