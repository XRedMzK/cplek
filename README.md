# C Plek (C |)

[![CI](https://github.com/XRedMzK/cplek/actions/workflows/ci.yml/badge.svg?branch=main)](https://github.com/XRedMzK/cplek/actions/workflows/ci.yml)
[![License MIT](https://img.shields.io/badge/license-MIT-2563eb)](LICENSE)

[Quick start](#quick-start) · [Examples](examples/) · [Diagnostics](#diagnostics-for-agents) · [Language reference](#language-reference) · [Contributing](CONTRIBUTING.md) · [Русский](README.ru.md)

C Plek is a compiled language for AI-written, human-reviewed code. Its compiler, `plekc`, reports errors with stable identifiers, source locations and suggested fixes. When arithmetic overflows, an agent can read the operands, the exact mathematical result and the limits of the destination type from a single JSON object.

**[The bootstrap compiler](bootstrap/plekc.plek) is written in C Plek.** On Linux x86-64, `plekc-native` compiles its own source and other programs in the same subset directly to static ELF. The full compiler, `plekc`, retains the C23 implementation, broader language support and structured diagnostics.

## Design principles

### [Simple Outside, Engineered Inside](docs/optimization.md)

Write `a / 8` to express division. The compiler may choose a faster calculation if it preserves the language guarantees and lets you inspect the transformation.

### [High-Level Stability, Low-Level Evolution](docs/stability.md)

Change the public API last. Every high-level interface needs a testable contract so the implementation can evolve without breaking callers. *Stable Above. Evolving Below.*

## Quick start

For a self-contained start, extract the [Linux x86-64 release](https://github.com/XRedMzK/cplek/releases/tag/v0.5.0) and run these commands inside it.

```sh
./plekc-native < examples/bootstrap.plek > answer
chmod +x answer
./answer
```

The answer is `42`. To rebuild the compiler itself, run `./plekc-native < bootstrap/plekc.plek > rebuilt` and compare the files with `cmp plekc-native rebuilt`. See [Bootstrapping](docs/bootstrap.md) for the subset, seed selection and reproducibility checks.

### Build the full compiler

You need Git, Make and a C23 compiler with `#embed` and `_BitInt(257)`. The tested setup is Linux x86-64 with Clang 21. You can also build `plekc` itself with `make CC=gcc` using GCC 15. The default backend requires `clang` on your `PATH`.

```sh
git clone https://github.com/XRedMzK/cplek.git
cd cplek
make
./plekc run examples/main.plek
```

[main.plek](examples/main.plek) prints `13.14`.

```c
#import from [standard] *

fn main() {
    let a: @int = 10
    let b: @float = 3.14
    let c: @float = a + b
    print(c)
}
```

The [definition of @float](lib/st-numeric.plek) explicitly allows conversion from `@int`. The compiler converts the left operand, then adds the numbers in `fp32`. To inspect that decision, run the checker with D2 diagnostics.

```sh
./plekc check examples/main.plek --diagnostics=D2 --format=json
./plekc build examples/main.plek -o examples/main
./examples/main
```

The full compiler can build a smaller native subset with `./plekc run examples/bootstrap.plek --backend=native`. Run `make bootstrap` to produce `build/plekc-native` and verify two successive self-builds.

## Diagnostics for agents

[overflow.plek](examples/overflow.plek) intentionally adds two `u8` values, `250` and `10`. The result needs nine bits.

```sh
./plekc check examples/overflow.plek --format=json --diagnostics=D2
```

The checker stops at the first error, exits with status 1 and writes a single JSON object to stderr. These are selected fields from the report.

```json
{
  "code": "E0201",
  "error": "INTEGER_OVERFLOW",
  "file": "examples/overflow.plek",
  "line": 4,
  "column": 19,
  "target": "u8",
  "operator": "+",
  "operands": [250, 10],
  "max": 255,
  "result": 260,
  "required_bits": 9,
  "write_blocked": true
}
```

The right fix depends on what the program should do. The compiler leaves that choice to the caller.

| Intended result | Expression for two `u8` operands | Behavior |
| --- | --- | --- |
| 260 | `u16(a) + u16(b)` | Widen both operands before adding and store the result in `u16` |
| 255 | `saturating_add(a, b)` | Clamp the sum to the maximum value |
| 4 | `wrapping_add(a, b)` | Add modulo 256 |

Combining different primitive types, such as `u8 + u16`, gives `E0102 TYPE_MISMATCH`. Declaring the result as `u16` does not widen the operands. Write `u16(a) + b` to select the wider type explicitly.

| Detail level | Fields and behavior |
| --- | --- |
| `D0` | `code`, `error`, `file`, `line` and `column`. Locations are one-based and count Unicode scalars. |
| `D1` | The default level adds the cause, a suggestion when available and the expected and received types for mismatches. |
| `D2` | Arithmetic errors include operand values and bounds. The `sources` field identifies variable declarations. A successful `check` reports type resolution and conversions in `resolution`. |

With `--format=json`, successful `check` and `build` commands write JSON to stdout. The `run` command reserves stdout for the program. On the default backend, the diagnostic format and level chosen at build time apply to runtime errors as well. Use a JSON reader that preserves large integers.

The [error schema](docs/diagnostics/error.schema.json) covers all three levels. The [integration guide](docs/diagnostics/README.md) includes six complete reports and explains how to handle new fields. Use `code` and `error` for program logic. The wording of `message` and `suggestion` can change.

## Language reference

- **Source files** use UTF-8 and the `.plek` extension. Identifiers start with a Latin letter or underscore and can also contain digits. Use `//` for comments. Separate simple statements with newlines. Semicolons are invalid.
- **Functions** declare parameter and return types. Programs start at `fn main() {}`. Functions support forward calls, `return`, blocks, `if`, `else` and `while`. Arguments and operands are evaluated from left to right.
- **Bindings** use `var` for explicitly typed globals and `let` for locals with optional type inference. Both require initializers. Use `var const` or `let const` to prevent reassignment. A visible name cannot be redeclared.
- **Numbers** include signed and unsigned 8-, 16-, 32-, 64- and 128-bit integers, plus `fp32` and `fp64`. Without a type context, integer literals default to `i32` and literals with a decimal point to `fp64`.
- **Arithmetic** supports `+`, `-`, `*`, `/`, integer remainder `%`, comparisons and compound assignment. Integer division truncates toward zero. The compiler checks known integer values statically. Generated code checks dynamic operations for overflow, division by zero and out-of-range conversions.
- **Conversions** such as `u16(a)` and `fp64(x)` work between integers, from integers to floating point and from `fp32` to `fp64`. Floating-point operations can round and do not use the integer overflow rules.

### Buffers, strings and streams

Use `var data: i32[1024] = 0` for a global buffer of 1024 zeroes. Its length must be an integer literal from 1 to 1,048,576. Reads (`data[i]`) and writes (`data[i] = value`) take a zero-based `i32` index. A write evaluates and bounds-checks the index once, before the value. Out-of-bounds access raises `E0204`. Only individual elements can be passed as values.

In `st-string`, `str_len(s)` counts Unicode scalar values and `code_at(s, i)` returns one scalar value by zero-based index. Both return `i32`. In `st-io`, `read_byte()` returns an `i32` from stdin (0–255) or −1 at EOF. Use `write_byte(n)` for stdout and `write_error_byte(n)` for stderr. Neither adds a newline. Use `exit_process(n)` to terminate. Bytes and exit codes take an `i32` from 0 to 255. Stream errors raise `E0304`.

### Function contracts

The [division example](examples/contracts.plek) checks the divisor on entry and the quotient on return. Import `<st-bool>` or `[standard]` for the predicates.

```c
fn divide(a: u32, b: u32) -> u32
    requires b != 0
    ensures result <= a
{
    return a / b
}
```

The compiler rejects a known violation during checking. Generated code checks dynamic arguments before entering the body and checks the converted `result` on every return path. Postconditions see the original parameter values. D2 reports both the clause and the offending call (`E0401`) or return (`E0402`).

```sh
./plekc run examples/contracts.plek
```

The example prints `4`. See the [contract design](docs/contracts.md) for scope and evaluation order.

### Decimal literals

Use one underscore between digits to improve readability. A decimal point needs a digit on each side. The compiler reports the first invalid separator or token.

| Source | Result |
| --- | --- |
| `let count: i64 = 9_000_000_000` | Valid. The explicit type is wide enough for the integer. |
| `let x: fp32 = 1_024.1_25` | Valid. The value is `1024.125`. |
| `42_`, `1__2`, `1_.0`, `1.2_` | `E0004 INVALID_NUMBER` at the misplaced underscore |
| `1.`, `1._0`, `1..0`, `1.2.3` | `E0004 INVALID_NUMBER` at the invalid dot |
| `.5` | `E0010 EXPECTED_TOKEN` at the leading dot. Write `0.5`. |
| `1e3`, `1.2e3` | `E0004 INVALID_NUMBER` at `e`. Exponent notation is unsupported. |

The compiler converts a decimal literal at the target precision. If it overflows, `E0203 FLOAT_OVERFLOW` points to the first digit. For example, a `1` followed by 39 zeros and `.0` overflows `fp32` but fits in `fp64`.

### Modules and type objects

The core supports functions and numeric computation without imports. Select individual modules or load the [standard package](lib/standard.plek).

| Import | Provides |
| --- | --- |
| `#import from <st-io> *` | `print(value)` with a trailing newline and byte I/O |
| `#import from <st-bool> *` | `bool`, `true`, `false`, comparisons, conditions, `!`, `&&`, `\|\|` |
| `#import from <st-string> *` | Unicode `char` and immutable strings of characters, `str` |
| `#import from <st-numeric> *` | `@int` backed by `i32`, `@float` by `fp32`, and `@double` by `fp64` |
| `#import from [standard] *` | All four modules |

#### Run a local package

[main.plek](examples/packages/main.plek) imports `[colors]` from the neighboring [colors.plek](examples/packages/colors.plek) and uses `<st-io>` for printing. The package defines `@channel_sum` with `u16` storage and a direct conversion from `u8`. This lets the compiler widen both color channels before adding them.

```sh
./plekc run examples/packages/main.plek
```

The program prints `260` for `250 + 10`. The compiler looks for `colors.plek` beside the main source file, even when you run the command from another directory with an absolute path. Start the package file with `[package colors]`, followed by imports and `object` definitions. Cyclic imports and name conflicts are errors.

#### Custom operators

[Pixel arithmetic](examples/pixel.plek) defines an `@pixel` backed by `u8`, a checked conversion from `u16` and a custom `operator +` using `saturating_add`. An implicit integer conversion requires the entire source range to fit. A checked conversion validates each value. The compiler considers direct rules only. Two valid directions without an explicit target object produce `E0108`.

More examples include a [neuron with ReLU](examples/neuron.plek) and a [global counter](examples/counter.plek).

## Compiler and tests

The [lexer](src/lexer.c) and [parser](src/parser.c) build the syntax tree. The [type checker](src/check.c) validates types, scopes and return paths. The [emitter](src/emit.c) lowers the checked tree to C23. The compiler and generated program share the [arithmetic checks](src/runtime.h). Clang produces native executables through LLVM.

```sh
./plekc build examples/main.plek --emit=c -o main.c
./plekc build examples/main.plek --emit=llvm -o main.ll
make test
```

Without `-o`, build artifacts go next to the source file.

### Native tests

Both [test suites](tests/README.md) are written in C Plek. The standalone compiler builds the runners as static Linux x86-64 executables. The runners start child programs and check their output, exit status, ELF headers, diagnostics and the [schema](docs/diagnostics/error.schema.json). The full suite exercises the C23 compiler and requires Clang on the search path.

```sh
make test
make test-native SEED=/absolute/path/to/plekc-native
```

The second command rebuilds and tests the standalone compiler without a C toolchain. A v0.4.0 or v0.5.0 standalone executable works as the seed. [TODO.md](TODO.md) records issues encountered while writing the compiler and tests.

The current prototype supports hosted programs. General-purpose arrays, pointers, `fp16`, `bf16`, `fp128`, memory and register tracing at D3–D4, a package manager and bare-metal targets are outside this version.

## Contributing

You can open a pull request from a fork without finding a reviewer. Start with a [good first issue](https://github.com/XRedMzK/cplek/labels/good%20first%20issue) or bring your own change. The [contribution guide](CONTRIBUTING.md) covers local tests, required checks and how maintainers choose PRs for auto-merge.

The [milestones](https://github.com/XRedMzK/cplek/milestones) track compiler stability, diagnostics for agents and function contracts. [Report a bug or propose a change](https://github.com/XRedMzK/cplek/issues/new/choose). For security issues, follow the [private reporting process](SECURITY.md).

## License

C Plek is available under the [MIT License](LICENSE).
