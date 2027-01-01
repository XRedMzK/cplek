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
| Native implementation | `SHR(a, 3)` | Shift right by three bits, filling with zeros. |

`DIV_U32` and `SHR` are explanatory notation. Write any `u32` value as `a = 8q + r` with `0 <= r < 8`. The low three bits contain exactly `r`. Discarding them leaves `q`. This explains why the rule works for every input in its domain.

The type matters. Signed division truncates toward zero, so `-9 / 8` gives `-1`. An arithmetic right shift by three gives `-2`. Applying the same rule to signed inputs would change the program.

For other constant divisors, the compiler may multiply by a precomputed value, shift and apply a correction if needed. For a 16-bit unsigned value, inverting the bits and subtracting the value from `0xFFFF` both produce its complement. Neither operation implements general division. Bitwise operations, SIMD and target-specific instructions are candidates whenever they preserve the required behavior.

## Inspect the implementation

```sh
set -e
make
./plekc explain examples/divide-by-eight.plek
./plekc explain examples/divide-by-eight.plek --format=json
./plekc build examples/divide-by-eight.plek -o build/divide
./build/divide
```

For inputs `7`, `8` and `9`, the program prints `0`, `1` and `1`. The optimizer emits `shr eax, 3` (bytes `c1 e8 03`) at the division. The [native tests](../tests/explain.plek) compare these bytes at the reported ELF offset and check every unsigned 16-bit input against ordinary division.

`plekc explain [FILE]` compiles the program and prints the decisions it made. Omit the file or use `-` to read stdin. The command writes no executable and never runs the program. A failed compilation produces diagnostics on stderr and no partial report. Imported functions keep their original file and position. Only user source is included. The report describes code emission, so a recorded expression may be in a branch that never executes.

For tools, `--format=json` returns `target` and an `optimizations` array. Each entry gives the source file, one-based range with exclusive end, normalized `source`, `rule`, `type`, `replacement`, `proof`, zero-based `elf_offset` and hex `bytes`. An empty byte string marks the point of an omitted guard. Compare against a build of the same source with identical format and diagnostic options, since embedded diagnostics change machine offsets. An empty list means no recorded rule applied. A report holds up to 65,536 entries.

| Rule | Condition and effect |
| --- | --- |
| `unsigned_division_by_power_of_two` | The dividend is `u8`, `u16`, `u32` or `u64`. The divisor is a single literal `2^k` with `k > 0`. Emit a logical right shift by `shift` bits. Evaluate the left operand once. |
| `fixed_array_index` | A nonnegative literal `index` is below the fixed `length`. Omit the dynamic guard. A literal outside the array still reports E0204 at compile time. |
| `bounded_loop_index` | In `for i in 0..len(a)`, the immutable index in `a[i]` is within this same fixed array or view. Emit its address calculation without the redundant guard. Preserve checks for other buffers, computed indices, pointers and resizable owners. |

For a bounds rule, `type` describes the index. This report follows the idea of [serialized optimization remarks](https://llvm.org/docs/Remarks.html) and includes bytes from the finished native image.

## Ordered dot products

The [vector library](../lib/vector.plek) uses the same loop for both widths.

```c
fn dot_fp32(a: view fp32, b: view fp32) -> fp32
    requires len(a) == len(b)
{
    let total: fp32 = 0.0
    for i in 0..len(a) { total += a[i] * b[i] }
    return total
}
```

Run `./plekc explain examples/dot.plek`. The rule `ordered_dot_product` emits [`mulps`](https://www.felixcloutier.com/x86/mulps) for four binary32 products or [`mulpd`](https://www.felixcloutier.com/x86/mulpd) for two binary64 products. It applies to this loop form regardless of function name. Both inputs must be read-only views of the same width, with equal lengths established by an executed `requires` clause or by using the same view twice. The sum must be an ordinary writable local scalar of that width. The body must consist of the one update with the indicated indices. Other bodies keep the scalar implementation.

The packed loop uses unaligned loads for complete groups only. For `n` inputs and `w` lanes, it processes `n - n % w` elements. The original loop finishes the tail and handles all inputs shorter than a group. The JSON report gives `lanes`, `accumulation`, the instruction bytes of the packed loop and its position in the executable. A scalar tail can have a separate bounds report.

[Reordering sums can change floating-point results](https://llvm.org/docs/Vectorizers.html#reductions). Each product rounds at the declared width. Each addition runs in the original order, without contraction or a tree reduction. The [example](../examples/dot.plek) starts at an unaligned element and includes cancellation and a one-element tail. It prints `2.0` and `10.0`. [Tests](../tests/simd.plek) compare the instruction bytes with the executable and check empty, aliased and shifted views, nonzero starting sums and scalar fallbacks.

### Reproducing the comparison

```sh
make test-vector
./plekc explain tools/vector-bench.plek
./plekc build tools/vector-bench.plek -o build/vector-bench
./build/vector-bench
```

The [native benchmark](../tools/vector-bench.plek) compares the public library calls with [independent scalar functions](../tools/scalar-vector.plek). The reference uses a `while` loop with a separate product variable. Check the report for two `ordered_dot_product` entries, both in `lib/vector.plek`. The native suite enforces this separation.

The tool warms each path and width with one call, then measures seven batches of 256 calls on the same 4,099-element inputs. It alternates which implementation goes first and reports the median time per batch in nanoseconds using [the Linux monotonic clock](bootstrap.md#linux-file-and-process-operations). Each measured call includes the length contract, loop control, arithmetic and a bitwise result check. The tool exits with status 1 on a mismatch and 2 on a clock error. A speed ratio here describes two complete implementations on one workload. It also reflects differences in bounds checks and loop overhead. CPU frequency, scheduling and other activity affect timing. CI requires matching results and does not impose a speed threshold.

The [reference suite](../tests/vector_reference.plek) compares both precisions at independently shifted addresses, lengths 0 through 65 and every pair in a set of 14 floating-point bit patterns. It exercises separate multiplication rounding, signed zeros, infinities, subnormals, NaN payloads, and full dense-layer outputs including ReLU. Both compiler configurations run under a 1 MiB stack limit.

## Proposed user-defined rules

The following sketch shows how a developer or an AI agent could propose a transformation. The [shift expression](integers.md#bitwise-operations) is executable. The `optimization` block remains a design proposal.

```text
optimization unsigned_division {
    match: a / 8
    require: type(a) == u32
    replace: a >> 3
}
```

The compiler should apply a rule only after verifying equivalence or checking a sufficient correctness argument for its full domain. Preserve the result and type, evaluation order and count, side effects, arithmetic failures and [function contracts](contracts.md). If the evidence is insufficient, keep the original operation.
