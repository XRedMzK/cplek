# Bootstrapping on Linux x86-64

The standalone compiler [`plekc-native`](../bootstrap/plekc.plek) is written in C Plek. It compiles its own source and other programs in the same subset. Each invocation reads one source file from stdin and writes a complete executable to stdout. Compile errors go to stderr with a line number and return status 1 before any executable bytes are written. Redirect stdout to a fresh file.

## Start with the release binary

Download the Linux x86-64 archive and `SHA256SUMS` from the [release](https://github.com/XRedMzK/cplek/releases/tag/v0.4.0). Run `sha256sum -c SHA256SUMS` in the download directory and extract the archive. In the extracted directory, try a rebuild and an independent program.

```sh
set -e
PATH=/nonexistent ./plekc-native < bootstrap/plekc.plek > rebuilt
chmod +x rebuilt
cmp plekc-native rebuilt
PATH=/nonexistent ./rebuilt < examples/bootstrap.plek > answer
chmod +x answer
./answer
```

The comparison succeeds silently and the example prints `42`. Only the seed executable and `bootstrap/plekc.plek` are needed to regenerate the compiler. The shell handles redirection and permissions. Compilation uses no external tools, C runtime, package files or libraries.

## Start with a source checkout

```sh
make bootstrap CC=clang-21
./build/plekc-native < examples/bootstrap.plek > answer
chmod +x answer
./answer
```

To skip the C23 build entirely, run `make bootstrap SEED=/absolute/path/to/plekc-native` with a trusted standalone seed. Both routes run each compiler with a search path containing no tools.

| Stage | Compiler used | Source | Output |
| --- | --- | --- | --- |
| 1 | `plekc --backend=native` or the standalone seed | `bootstrap/plekc.plek` | `build/stage1` |
| 2 | `build/stage1` | Same file | `build/stage2` |
| 3 | `build/stage2` | Same file | `build/stage3` |

Make compares stages 2 and 3 byte for byte before copying the final compiler to `build/plekc-native`. This is a fixed point for the given source and target. [CI tests](../tests/test_bootstrap.py) also compare stage 1, check ELF segments, compile a modified compiler with a different diagnostic, run independent programs and reject malformed input. Reproducibility alone cannot establish that the initial seed is trustworthy.

## Standalone language subset

- Use one UTF-8 file with ASCII identifiers, newline-separated statements and `//` comments. Import `[standard]` or individual `<st-io>`, `<st-bool>` and `<st-string>` modules. The standalone compiler recognizes these directly.
- Values include `i8`, `i16`, `i32`, `u8`, `u16`, `u32`, `bool`, `char` and `str`. Decimal integers accept underscore separators. Strings and characters support the full compiler's escapes. Indexing counts Unicode scalars. Byte streams carry all 256 byte values.
- Global scalars use literal initializers. A global `var data: i32[1024] = 0` declares a checked buffer. Use `let` for locals, `const` after `var` or `let` for immutable scalars and compound assignments for mutable integer scalars.
- Functions support recursion, typed parameters and returns, `if`, `else`, `while`, `requires` and `ensures`. Contracts read entry parameters and postconditions can read `result`. Checks execute at runtime and report E0401 or E0402. Try [counter](../examples/counter.plek), [unsigned division](../examples/divide-by-eight.plek) and [contracts](../examples/contracts.plek).
- The compiler checks types and scopes while emitting code. Integer operations, conversions and indexing are checked. Contextual literal inference is limited. Use explicit conversions in ambiguous expressions. The full compiler still handles packages, type objects, floats, 64- and 128-bit integers, detailed JSON diagnostics and static evaluation of contracts.
- Limits are 262,144 source scalars, 65,536 tokens, 4,096 simultaneously visible symbols, 8,192 parameter declarations, 128 nested parser levels, 65,536 call sites and 1,048,576 elements per buffer. The image and global storage limits below apply to both emitters.

## Direct code generation

The full compiler, `plekc`, is the initial seed. Building it from source requires a C23 compiler. Once built, it can generate static Linux x86-64 executables directly from the checked syntax tree. The following commands run without a C compiler, assembler or linker on the search path.

```sh
PATH=/nonexistent ./plekc build examples/bootstrap.plek --backend=native -o answer
./answer
PATH=/nonexistent ./plekc run examples/bootstrap.plek --backend=native
```

Both runs print `42`. The [native emitter](../src/native.c) writes ELF64 headers, machine instructions and Unicode scalar data directly. An RX segment holds code and literals. A separate RW segment contains zero-initialized globals. There is no ELF interpreter or dynamic library dependency. Programs use Linux system calls for byte streams and process exit.

## Supported by the native seed

- Values of type `i32`, `bool` and `str`, global `i32` buffers, local variables and parameters.
- Checked arithmetic, comparisons, assignment, `if`, `else`, `while`, forward and recursive calls, and `return`.
- `print(i32)`, `read_byte()`, `write_byte(n)`, `write_error_byte(n)`, `exit_process(n)`, `str_len(s)` and `code_at(s, i)`.
- A maximum 1 MiB executable and 256 MiB of global variables. Recursion uses the process stack.

Static checks still use the full front end. Runtime failures exit with status 1 and write a code to stderr. Codes include `E0201` for overflow, `E0202` for zero division, `E0204` for indexing and `E0304` for byte I/O. With `--format=json`, the native seed emits D0 runtime diagnostics, including a source location. The shared integer printer uses the entry point for I/O failures. D1 and D2 runtime details are available on the full backend.

`--backend=native` rejects unsupported features with `E0305`. It never falls back to another backend. For other widths, floats, type objects, contracts, wrapping and saturating arithmetic or the full output format, use the default `--backend=c`. That path still uses C and Clang, including for `--emit=llvm`.
