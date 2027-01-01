# Simple Outside, Engineered Inside

[Русский](optimization.ru.md)

**Optimize the implementation while preserving every semantic guarantee.** C Plek lets the author describe the computation and leaves room for the compiler to choose how to perform it. This extends abstraction from types and data to the method of computation itself.

1. Choosing an abstraction should not force a performance penalty.
2. A simple interface can support an implementation as sophisticated as the task demands.
3. Every optimization should be open to inspection. A reviewer should be able to see what changed, where it changed and why the replacement is valid.

## One division, three levels

The [example program](../examples/divide-by-eight.plek) uses an unsigned 32-bit value.

```c
let result: u32 = a / 8
```

| Level | Expression | Meaning |
| --- | --- | --- |
| Source | `a / 8` | Request the integer quotient. |
| Semantics | `DIV_U32(a, 8)` | For every `u32` input, return the whole part of the nonnegative quotient. |
| Possible implementation | `SHR(a, 3)` | Shift right by three bits, filling with zeros. |

`DIV_U32` and `SHR` are explanatory notation. Write any `u32` value as `a = 8q + r` with `0 <= r < 8`. The low three bits contain exactly `r`. Discarding them leaves `q`. This explains why the rule works for every input in its domain.

The type matters. Signed division truncates toward zero, so `-9 / 8` gives `-1`. An arithmetic right shift by three gives `-2`. Applying the same rule to signed inputs would change the program.

For other constant divisors, the compiler may multiply by a precomputed value, shift and apply a correction if needed. For a 16-bit unsigned value, inverting the bits and subtracting the value from `0xFFFF` both produce its complement. Neither operation implements general division. Bitwise operations, SIMD and target-specific instructions are candidates whenever they preserve the required behavior.

## Inspect the current compiler

After building `plekc`, run these commands from the repository root.

```sh
mkdir -p build
./plekc run examples/divide-by-eight.plek
./plekc check examples/divide-by-eight.plek --diagnostics=D2 --format=json
./plekc build examples/divide-by-eight.plek --emit=c -o build/divide-by-eight.c
./plekc build examples/divide-by-eight.plek --emit=llvm -o build/divide-by-eight.ll
```

The inputs `7`, `8` and `9` print `0`, `1` and `1` on separate lines. D2 resolves `/` as `u32`. The generated C calls `p_math` with `'/'`. With Clang 21 on Linux x86-64, the LLVM IR for this loop contained `lshr i32` with a shift count of `3`. Other builds may choose different instructions or compute a constant result in advance. The test checks the observable results.

## Proposed user-defined rules

The following sketch shows how a developer or an AI agent could propose a transformation. Both `optimization` blocks and `>>` expressions are proposed syntax. The current parser rejects them.

```text
optimization unsigned_division {
    match: a / 8
    require: type(a) == u32
    replace: a >> 3
}
```

The compiler should apply a rule only after verifying equivalence or checking a sufficient correctness argument for its full domain. Preserve the result and type, evaluation order and count, side effects, arithmetic failures and [function contracts](contracts.md). If the evidence is insufficient, keep the original operation.

An inspection report should identify the source location, rule, matched types and conditions, original operation, replacement and justification. Today D2 and the emitted C and LLVM IR expose individual stages. A report connecting those stages is a design goal.
