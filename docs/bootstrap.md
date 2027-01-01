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

- One ASCII source file with newline-separated statements and `//` comments. Use `#import from [standard] *` once at the top for booleans, comparisons, strings and I/O. The standalone compiler recognizes this import directly.
- Globals use `var n: i32 = 0` (or `var const n: i32 = 0`) with a signed decimal literal, or a zero-filled buffer such as `var data: i32[1024] = 0`. Use `let` (or `let const`) for locals with an optional type. Parameters and return types are explicit. Types are `i32`, `bool` and `str`. String literals contain unescaped ASCII text. Byte streams still carry all 256 byte values.
- Use `fn main() {}`, functions, recursion, `return`, `if`, `else`, `while`, assignment, indexing, arithmetic and comparisons. Decimal integers accept `_` separators between digits, such as `1_000`. Scalars of type `i32` support `+=`, `-=`, `*=`, `/=` and `%=` on local and global variables and parameters; `const` bindings and buffer elements reject reassignment, including compound assignment. Available calls are listed below. The standalone parser does not implement packages, casts, contracts, type objects or the full compiler's diagnostic protocol.
- The compiler checks types and scopes while generating code. Arithmetic and bounds checks execute at runtime, even for constant operands. A failed runtime check writes a short error code to stderr and exits with status 1.
- Limits are 256 KiB of input, 65,536 tokens, 4,096 simultaneously visible symbols, 8,192 parameter declarations, 128 nested parser levels, 65,536 call sites and 1,048,576 elements per buffer. The image and global storage limits below apply to both emitters.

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
- Checked arithmetic, comparisons, assignment (including compound assignment on `i32` scalars), `const` bindings, decimal `_` separators, `if`, `else`, `while`, forward and recursive calls, and `return`.
- `print(i32)`, `read_byte()`, `write_byte(n)`, `write_error_byte(n)`, `exit_process(n)`, `str_len(s)` and `code_at(s, i)`.
- A maximum 1 MiB executable and 256 MiB of global variables. Recursion uses the process stack.

Static checks still use the full front end. Runtime failures exit with status 1 and write a code to stderr. Codes include `E0201` for overflow, `E0202` for zero division, `E0204` for indexing and `E0304` for byte I/O. With `--format=json`, the native seed emits D0 runtime diagnostics, including a source location. The shared integer printer uses the entry point for I/O failures. D1 and D2 runtime details are available on the full backend.

`--backend=native` rejects unsupported features with `E0305`. It never falls back to another backend. For other widths, floats, type objects, contracts, wrapping and saturating arithmetic or the full output format, use the default `--backend=c`. That path still uses C and Clang, including for `--emit=llvm`.
