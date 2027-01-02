# C Plek (C |)

[![CI](https://github.com/XRedMzK/cplek/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/XRedMzK/cplek/actions/workflows/ci.yml)
[![License MIT](https://img.shields.io/badge/license-MIT-2563eb)](LICENSE)

[Quick start](#quick-start) · [Examples](examples/) · [Diagnostics](docs/diagnostics/README.md) · [Contributing](CONTRIBUTING.md) · [Русский](README.ru.md)

C Plek is a language for AI-written, human-reviewed programs. Its [compiler](bootstrap/plekc.plek) is written in C Plek and emits Linux x86-64 executables directly. Static linking is the default. One native compiler builds itself, the examples and the test runners.

## Quick start

On Linux x86-64, use GNU Make and standard shell utilities. A checkout includes a [verified native seed](bootstrap/seed/README.md). Building works offline without an external compiler, assembler, linker or language runtime.

```sh
set -e
make
./plekc run examples/main.plek
make test
```

The example prints `42`. To inspect the overflow in the [diagnostic example](examples/overflow.plek), run a check. This intentionally returns 1 and prints a JSON object to stderr.

```sh
./plekc check examples/overflow.plek --format=json --diagnostics=D2
```

D2 identifies the two `u8` bindings, their values `[250, 10]`, the exact sum `260` and the upper bound `255`. The [diagnostics guide](docs/diagnostics/README.md) covers all three levels.

To keep an executable, use `./plekc build examples/main.plek -o build/answer` and run `./build/answer`. Use `./plekc --help` for options and `./plekc --version` to identify a build.

The stream interface reads one UTF-8 program on stdin and writes ELF bytes to stdout. Always redirect to a fresh file. A rejected program returns 1 and reports the error on stderr. [Bootstrapping](docs/bootstrap.md) explains how to rebuild from an independent seed.

## A checked buffer

```c
#import from [standard] *

fn sum(input: view i32) -> i32 {
    let total = 0
    for i in 0..len(input) {
        total += input[i]
    }
    return total
}

fn main() {
    let values: i32[3] = {10, 12, 20}
    print(sum(values))
}
```

A [fixed array](docs/reviewable-code.md#initializing-arrays) takes one value to repeat or a complete list in source order. A view carries a length and borrows the caller's storage. Writes require `mut` in the signature and the call. Try [sorting a slice](examples/views.plek), [function contracts](examples/contracts.plek) and [checked unsigned arithmetic](examples/divide-by-eight.plek).

## Language reference

- Use [signed and unsigned integers](docs/integers.md) of 8, 16, 32 or 64 bits, `bool`, `char` and `str`. Use [binary and hexadecimal literals](examples/literals.plek) such as `0b1111_0000` and `0xFF`. Arithmetic, casts and indexing are checked. Logical operators short-circuit.
- [Floating point](docs/floats.md) supports `fp32` and `fp64`, directly rounded decimal literals, `sqrt`, special values, checked conversions and [bit inspection](examples/fp-bits.plek). `print` preserves finite values across decimal round trips.
- Run `./plekc run examples/model.plek` for a [two-layer network](examples/model.plek). The compiler checks the weight count, byte budget and alignment before execution.
- [bfloat16 weights](docs/bfloat16.md) use two bytes each and keep multiplication and accumulation in `fp32`. Try `./plekc run examples/bfloat16.plek` or `make test-bfloat16`.
- Try `./plekc run examples/neuron.plek` and [a dense layer](examples/dense.plek). The [vector module](docs/floats.md#vector-operations) checks shapes before writing to caller storage.
- [Bitwise operators](docs/integers.md#bitwise-operations) keep the declared width. Try `./plekc run examples/bits.plek` for RGB channels and flags. Invalid shifts report E0213 with the count and allowed range at D2.
- [Control flow and views](docs/reviewable-code.md) cover local arrays, half-open ranges, `while`, [`do`/`while`](examples/do-while.plek), `break`, `continue` and explicit mutation. An [exhaustive switch](examples/switch.plek) lists missing cases at compile time.
- [Typed pointers](docs/memory.md) borrow storage and retain its bounds. Try `./plekc run examples/pointers.plek` to swap a scalar and an array element.
- [Atomic operations](docs/atomics.md) support checked integer updates, compare-exchange and explicit memory orders. Try `./plekc run examples/atomics.plek`.
- Run [four concurrent processes](docs/atomics.md#concurrent-workers) with `./plekc run examples/workers.plek`. They share two counters and publish results through release/acquire flags.
- [Volatile accesses](docs/memory.md#volatile-access) preserve each evaluated read or write at its declared width. See the [example](examples/volatile.plek).
- [Heap storage](docs/memory.md#owning-a-heap-buffer) uses typed owners with automatic cleanup on scope exit and explicit early release. Try `./plekc run examples/heap.plek` or [grow a buffer as input arrives](examples/grow.plek).
- [Source modules](docs/modules.md) import functions, records, enums, unions and global bindings with `#import from "math/summary.plek" *`. Try `./plekc run examples/modules/main.plek`.
- [Enums](docs/enums.md) give each state a name and a checked `i32` code. Run `./plekc run examples/enums.plek` or inspect the codes with `./plekc api examples/enums.plek`.
- [Tagged unions](docs/unions.md) store one active alternative. An exhaustive `switch` gives each arm its own typed payload. Try `./plekc run examples/unions.plek`.
- [Checked results](docs/results.md) require handling both `Ok` and `Err` or forwarding the pair. Try `./plekc run examples/results.plek` for a recoverable division error.
- [Function values](docs/functions.md) let you store, return and call a typed function. Run `./plekc run examples/functions.plek` to transform a slice with a function from a record.
- [Records](docs/reviewable-code.md#records-by-value) can contain [nested records and tagged unions](examples/nested.plek). Functions accept and return records by value. Choose [`repr(C)`](docs/layout.md) for a System V layout and inspect field offsets with `./plekc api examples/layout.plek --format=json`. [Explicit alignment](docs/layout.md#explicit-alignment) applies to records, fields and storage. Try `./plekc run examples/alignment.plek`.
- [Bit-fields](docs/layout.md#bit-fields) use `bits(N)` and optional `at(P)` on integers and booleans. Writes that exceed the field range report E0217. Run `./plekc run examples/bit-fields.plek` and inspect `./plekc api examples/bit-layout.plek --format=json`.
- [Word conversions](docs/layout.md#converting-a-record-to-an-unsigned-word) map bit-field records to unsigned integers and clear padding. Try `./plekc run examples/packed-word.plek`.
- [Foreign calls](docs/ffi.md) use explicit `extern` signatures and `unsafe` blocks. On glibc, try [floating-point math](examples/ffi-math.plek), [returning a record](examples/ffi-records.plek) or `./plekc run examples/ffi-sort.plek` for a C Plek callback passed to `qsort`. The compiler itself stays static.
- [Native sorting](docs/sort.md) provides eight algorithms over `mut view i32`, custom order and stable key sorting. Try `printf '8\n-3\n2\n' | ./plekc run tools/number-sort.plek`.
- [Checked input](docs/input.md) parses byte slices, strings and UTF-8 lines with `i32 or ParseError`. Try `printf '1\nbad\n42\n' | ./plekc run examples/checked-input.plek` to see recovery.
- [Text and decimal input](docs/text.md) use caller-owned buffers and return a status with each result. Try `printf '42\n' | ./plekc run examples/input.plek`.
- [Contracts](docs/contracts.md) check `requires` at entry and `ensures` on return. [D2 reports](docs/contracts.md#inspect-the-evaluated-comparison) show the failing clause, active call or return, and observed comparison operands.
- [Constant expressions](docs/constants.md) set global values, array lengths, enum codes, alignment and bit-field layout. Review the effective values with `plekc api`.
- [Static assertions](docs/contracts.md#static-assertions) check constant properties during compilation. Run `./plekc run examples/static-assert.plek` for a packet layout check.
- [Arena-backed text](packages/text/) and [bounded collections](packages/collections/) are native source modules. Run their demos and contract tests with `make test-packages`.
- [UTF-8 buffers for foreign calls](docs/ffi.md#nul-terminated-utf-8) reject interior NUL and short output before writing. Run `./plekc run examples/cstr.plek` on glibc or `make test-cstr` for the native checks.
- [Checked formatting](docs/format.md) validates a pattern and all arguments before writing Unicode scalars to a caller buffer. Run `./plekc run examples/format.plek` or `make test-format`.
- [System V variadic imports](docs/ffi.md#variadic-imports) apply the default argument promotions at each call site. On glibc, try `./plekc run examples/ffi-variadic.plek`.
- [Typed variadic functions](docs/variadic.md) accept individual values or an existing slice. Try `./plekc run examples/variadic.plek`.
- [Ordered SIMD](docs/optimization.md#ordered-dot-products) computes four `fp32` or two `fp64` products at a time and accumulates in source order. Compare with a scalar reference using `make test-vector` and `./plekc run tools/vector-bench.plek`.
- [Optimization reports](docs/optimization.md#inspect-the-implementation) show source ranges, proof conditions and emitted bytes. Try `./plekc explain examples/divide-by-eight.plek --format=json`.
- [API snapshots](docs/api.md) show public signatures and contracts. Run `./plekc api lib/text.plek --format=json` for machine-readable output or `make check-api` to compare the text, decimal, input, sort, vector, bfloat16, format, cstr, io, encoding and utf8 modules to their reviewed baselines.
- [Binary I/O](docs/io.md) reads and writes checked `u8` slices. Errors carry the operation, errno and completed byte count. Try `./plekc run examples/copy-bytes.plek < examples/main.plek`.
- [UTF-8 and JSON writers](docs/io.md#utf-8-and-json-strings) accept strings or scalar slices and report byte counts. Try `./plekc run examples/write-json.plek`.
- The [Linux system module](docs/bootstrap.md#linux-file-and-process-operations) provides file and process operations. [Tests](tests/README.md) run in C Plek.

## Migration

Starting with v0.23.0, [`enum_name`](docs/enums.md) is reserved. Keep `encoding.plek` beside `cstr.plek` when copying the library. Existing `cstr` signatures are unchanged.

Starting with v0.22.0, `len` of a fixed array participates in compile-time checks. Code that indexes an array at its own length now reports E0204 during compilation. [API snapshots](docs/api.md) show effective constant expressions and retain the original spelling of lone integer literals.

Starting with v0.21.0, `static_assert` is reserved. [Numeric conversions](docs/integers.md#expressions-inside-conversions) now accept literal-first arithmetic such as `u8(255 - i)` with `i: i32`. Contract failures honor the selected JSON level.

Starting with v0.20.0, keep `lib/bfloat16.plek` beside `lib/vector.plek` when copying the library. Existing vector signatures are unchanged.

Starting with v0.15.0, `fp32`, `fp64`, `fp_bits`, `fp32_from_bits`, `fp64_from_bits`, `sqrt`, `is_finite`, `is_infinite` and `is_nan` are reserved.

Starting with v0.13.0, `union` and `is_variant` are reserved. Keep `lib/decimal.plek` beside `lib/text.plek` when copying the library. Existing text signatures are unchanged.

The compiler reserves `enum`, `switch`, `case`, `default` and `do` starting with v0.12.0. Rename previous uses of these words as identifiers.

The native compiler is the only implementation on this branch. Older releases supported additional numeric types, type objects, package loading and output modes. [Migration examples](docs/proposals/) keep that work available for future native implementations. See [TODO](TODO.md) for known limitations.

## Design principles

[Simple Outside, Engineered Inside](docs/optimization.md) keeps the interface simple while requiring inspectable, equivalent optimizations. [High-Level Stability, Low-Level Evolution](docs/stability.md) puts testable public contracts first. *Stable Above. Evolving Below.*

[MIT license](LICENSE)
